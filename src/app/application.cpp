#include "application.hpp"

#include <algorithm>
#include <charconv>
#include <cstring>

#include <nst/inplace_vector.hpp>
#include <nst/teensy/rotary_encoder.hpp>
#include <nst/teensy/trellis.hpp>

#include "config/pinouts.hpp"
#include "engine/display_engine.hpp"
#include "engine/engine.hpp"
#include "io/sd_card.hpp"

namespace sndbx {
namespace {

// added to by input devices, consumed by application
static InputEventQueue event_queue;

using namespace nst::teensy;

// Input devices
static auto keypad = make_multitrellis<pinouts::trellis_addrs>(event_queue);
static auto knobs = make_encoder_array(pinouts::encoder_pins);
static auto buttons = make_button_array(pinouts::button_pins);

// App core
static Engine engine;
static DisplayEngine display{keypad.multitrellis()};

static App application;

// Push any input events into the queue
static void update_input_devices() {
	keypad.poll();
	for (auto &knob : knobs) {
		knob.poll(event_queue);
	}
	for (auto &button : buttons) {
		button.poll(event_queue);
	}
}

// Empty the queue and give events to the app
static void process_events() {
	while (!event_queue.is_empty()) {
		std::visit(application, event_queue.pop());
	}
}

} // namespace

//******************************************************************************
// App startup
namespace app {

void init() {
	Serial.begin(115200);

	if (!sd_card::init()) {
		Serial.println("SD card failed.");
	}

	audio::allocate_blocks();
	audio::enable_audio_shield(0.05f);

	display.led_brightness(0.3f);
	display.clear_screen();
	display.draw_splash_screen();
}

void loop() {
	update_input_devices();
	process_events();
	application.update();
}
} // namespace app
//******************************************************************************

namespace {

static void display_error(sndbx::Error e) {
	const auto msg = [e]() -> std::string_view {
		switch (e) {
		case Error::CAPACITY_REACHED:
			return "cannot create more modules.";
		case Error::MODULE_AUDIO_FAILED:
			return "audio memory exhausted.";
		case Error::MODULE_POOL_EXHAUSTED:
			return "cannot create more of this module.";
		case Error::LOCATION_OCCUPIED:
			break;
		case Error::NONE:
			break;
		}
		return "";
	}();

	if (!msg.empty()) {
		display.clear_screen();
		display.draw_screen<ui::ErrorDisplay>(msg.data());
	}
}

static void populate_ctrl_vals(Controllable &module, ModulePosition pos) {
	for (std::size_t i{}; i < module.num_controls(); ++i) {
		const ControlChange dummy{i, 0};
		display.update_module_ctrl(pos, i, module.change_control(dummy));
	}
}

static bool create_module(ModuleType type, ModulePosition pos) {
	auto result = engine.create_module(type, pos);
	if (!result) {
		display_error(result.error());
		return false;
	}
	nst::invoke_if<Displayable>(*result, [pos](const auto &module) {
		display.add_module(module, pos);
	});
	nst::invoke_if<Controllable>(*result, [pos](auto &module) {
		// initialize control values
		populate_ctrl_vals(module, pos);
	});
	return true;
}

static void delete_module(ModulePosition pos) {
	const auto type = engine.get_module_type(pos);
	if (type == module_type<Sequencer>) {
		for (const auto [_, pos] : engine.sequencer_data(pos).steps) {
			display.reset(pos);
		}
	} else if (type == module_type<Keyboard>) {
		for (const auto [_, pos] : engine.keyboard_data(pos).keys) {
			display.reset(pos);
		}
	}

	engine.delete_module(pos);
	display.reset(pos);
}

// precondition: at least 1 src->dst connection exists
static auto get_connection(ModulePosition src, ModulePosition dst) {
	for (const auto &c : engine.connections()) {
		if (c.src_pos == src && c.dst_pos == dst) {
			return c;
		}
	}
	nst::unreachable();
}

static void draw_frame(const Animatable &m) {
	m.draw(display.screen().current_frame());
}

static void draw_module_bank_entry(const ModuleBankEntry &e) {
	display.clear_screen();
	display.draw_screen<ui::BankDisplayPage>(e.name, e.description, e.color);
}

static void draw_all_connections() {
	for (const auto &c : engine.connections()) {
		const auto src_pos = c.src_pos;

		const auto path_color = [src_pos]() {
			const auto d = engine.get_module(src_pos).get_if<Displayable>();
			return d ? (d->led_color() * 0.08f) // dimmer source module color
			         : nst::teensy::ColorRGB{0x111111};
		}();
		display.draw_connection(src_pos, c.dst_pos, path_color);
	}
}

// delta is 1 or -1. returns true if a step was added or subtracted successfully
static bool change_sequencer_length(ModulePosition seq_pos, int delta) {
	if (delta > 0) {
		auto step_pos = engine.add_sequencer_step(seq_pos);
		if (!step_pos) {
			return false;
		}
		display.add_module(engine.get_module(*step_pos).get<Displayable>(),
		                   *step_pos);
		return true;
	} else if (delta < 0) {
		auto step_pos = engine.remove_sequencer_step(seq_pos);
		if (!step_pos) {
			return false;
		}
		display.reset(*step_pos);
		display.clear_led_grid();
		draw_all_connections();
		return true;
	}
	return false;
}

static bool change_keyboard_length(ModulePosition kbd_pos, int delta) {
	if (delta > 0) {
		auto key_pos = engine.add_keyboard_key(kbd_pos);
		if (!key_pos) {
			return false;
		}
		display.add_module(engine.get_module(*key_pos).get<Displayable>(),
		                   *key_pos);
		return true;
	} else if (delta < 0) {
		auto key_pos = engine.remove_keyboard_key(kbd_pos);
		if (!key_pos) {
			return false;
		}
		display.reset(*key_pos);
		display.clear_led_grid();
		draw_all_connections();
		return true;
	}
	return false;
}

static bool is_in_module_grid(ModulePosition pos) {
	return pos.value < config::bank_start_idx;
}

static bool is_in_module_bank(ModulePosition pos) {
	return pos.value >= config::bank_start_idx;
}

static auto key_num_to_pos(std::uint16_t key_num) {
	return ModulePosition{static_cast<std::uint8_t>(key_num)};
}

// for all modules, call f with position
template <typename Func> void for_all_modules(Func &&f) {
	for (std::uint8_t i{}; i < limits::grid_size; ++i) {
		const auto pos = ModulePosition{i};
		if (engine.has_module(pos)) {
			std::forward<Func>(f)(pos);
		}
	}
}

static void load_modules(File &patch_file) {
	ModulePosition pos{};

	ModulePosition sequencer_pos{};
	std::uint8_t cur_sequencer_step{};

	ModulePosition keyboard_pos{};
	std::uint8_t cur_keyboard_key{};

	char line[limits::max_file_line_len + 1];
	while (patch_file.available()) {
		const auto len =
		    patch_file.readBytesUntil('\n', line, sizeof(line) - 1);
		if (len == 0) {
			continue;
		}
		line[len] = '\0';
		if (line[0] == '\0') {
			continue;
		}
		if (strncmp(line, "connections:", 12) == 0) {
			break;
		}

		std::uint8_t value{};
		if (strncmp(line, "pos:", 4) == 0) {
			std::from_chars(line + 5, line + len, value);
			pos = ModulePosition{value};
			continue;
		}

		if (strncmp(line, "type:", 5) == 0) {
			// pos is set if "type" is reached
			std::from_chars(line + 6, line + len, value);
			const auto type = ModuleType{value};

			if (create_module(type, pos)) {
				auto &m = engine.get_module(pos);

				nst::invoke_if<Serializable>(m, [&patch_file](auto &module) {
					module.load(patch_file);
				});
				nst::invoke_if<Controllable>(m, [pos](auto &module) {
					populate_ctrl_vals(module, pos); // update newly loaded controls
				});

				if (type == module_type<Sequencer>) {
					sequencer_pos = pos;
					cur_sequencer_step = 0;
				}
				if (type == module_type<Keyboard>) {
					keyboard_pos = pos;
					cur_keyboard_key = 0;
				}
			}
		}
		// sequencer pos should be set by here
		if (strncmp(line, "step:", 5) == 0) {
			float amplitude;
			if (parse_float(line + 6, line + len, amplitude) &&
			    change_sequencer_length(sequencer_pos, 1)) {
				auto &step_data = engine.sequencer_data(sequencer_pos).steps;
				step_data[cur_sequencer_step++].step->set_amplitude(amplitude);
			}
		}
		// keyboard pos should be set by here
		if (strncmp(line, "key:", 4) == 0) {
			float amplitude;
			if (parse_float(line + 5, line + len, amplitude) &&
			    change_keyboard_length(keyboard_pos, 1)) {
				auto &key_data = engine.keyboard_data(keyboard_pos).keys;
				key_data[cur_keyboard_key++].key->set_amplitude(amplitude);
			}
		}
	}
}

static void load_connections(File &patch_file) {
	// store fields for engine.connect()
	ModuleConnection c{};

	char line[limits::max_file_line_len + 1];
	while (patch_file.available()) {
		const auto len =
		    patch_file.readBytesUntil('\n', line, sizeof(line) - 1);
		if (len == 0) {
			continue;
		}
		line[len] = '\0';
		if (line[0] == '\0') {
			continue;
		}
		if (strncmp(line, "end", 3) == 0) {
			break;
		}

		std::uint8_t value{};
		if (strncmp(line, "src:", 4) == 0) {
			std::from_chars(line + 5, line + len, value);
			c.src_pos = ModulePosition{value};
			continue;
		}
		if (strncmp(line, "dst:", 4) == 0) {
			std::from_chars(line + 5, line + len, value);
			c.dst_pos = ModulePosition{value};
			continue;
		}
		if (strncmp(line, "in:", 3) == 0) {
			std::from_chars(line + 4, line + len, value);
			c.input_idx = value;
			continue;
		}
		if (strncmp(line, "out:", 4) == 0) {
			std::from_chars(line + 5, line + len, value);
			c.output_idx = value;
			// connect once we have all the fields
			engine.connect(c.src_pos, c.output_idx, c.dst_pos, c.input_idx);
		}
	};
}

// overwrites if file at 'path' already exists
static bool save_patch(const char *path) {
	SD.remove(path);
	auto file = SD.open(path, FILE_WRITE);
	if (!file) {
		return false;
	}

	file.println("modules:");

	for_all_modules([&file](ModulePosition pos) {
		const auto type = engine.get_module_type(pos);
		if (type == module_type<SequencerStep> ||
		    type == module_type<KeyboardKey>) {
			return; // steps/keys are recreated later
		}
		// header
		file.printf("pos: %d\n", pos.value);
		file.printf("type: %d\n", type.value);

		// per-module data
		if (auto module = engine.get_module(pos).get_if<Serializable>()) {
			module->save(file);
		}

		file.print('\n');
	});

	file.println("connections:");

	for (const auto &c : engine.connections()) {
		file.printf("src: %d\n", c.src_pos.value);
		file.printf("dst: %d\n", c.dst_pos.value);
		file.printf("in: %d\n", c.input_idx);
		file.printf("out: %d\n", c.output_idx);
		file.print('\n');
	}
	file.println('\0');
	file.close();
	return true;
}

static void load_patch(const char *path) {
	auto patch_file = SD.open(path, FILE_READ);
	if (!patch_file) {
		return;
	}
	for_all_modules([](auto pos) { delete_module(pos); });
	display.clear_led_grid();

	load_modules(patch_file);
	load_connections(patch_file);
	draw_all_connections();
	patch_file.close();
}

// Store data related to certain user actions
struct TimedAction {
	std::uint32_t time_started{};
	bool is_started{};
};

static void start(TimedAction &action, std::uint32_t time) {
	action.time_started = time;
	action.is_started = true;
}

static void reset(TimedAction &action) {
	action.is_started = false;
	action.time_started = 0;
}

static struct : TimedAction {
	std::size_t bank_index;
} create_module_action{};

static struct : TimedAction {
	ModulePosition src_pos;
	bool timeout(std::uint32_t now_ms) { return now_ms - time_started > 1500; }
} patch_modules_action{};

static struct : TimedAction {
	ModulePosition pos;
	bool time_reached(std::uint32_t now_ms) {
		return now_ms - time_started > 800;
	}
} delete_module_action{};

static void start_create_module_action(ModulePosition bank_pos,
                                       std::size_t bank_start) {
	start(create_module_action, 0);
	const auto bank_index = bank_pos.value - config::bank_start_idx;
	create_module_action.bank_index =
	    (bank_index + bank_start) % module_bank.size();
}

// does nothing if action is already started
static void start_patch_modules_action(ModulePosition src_pos,
                                       std::uint32_t time) {
	if (patch_modules_action.is_started) {
		return;
	}
	start(patch_modules_action, time);
	patch_modules_action.src_pos = src_pos;
}

static void start_delete_module_action(ModulePosition delete_pos,
                                       std::uint32_t time) {
	if (!buttons[config::shift_button_num].is_pressed()) {
		return;
	}
	start(delete_module_action, time);
	delete_module_action.pos = delete_pos;
}

} // namespace

void App::update() {
	switch (app_state_) {
	case State::EDIT:
		display.draw_module_bank(bank_window_);
		// [[fallthrough]] bank drawn only for edit mode, modules drawn for both
	case State::VIEW: {
		display.draw_modules();
	}
	default:
		break;
	};

	switch (display_state_) {
	case DisplayState::DIALOG:
		break;
	case DisplayState::MODULE: {
		if (selection_) {
			const auto &selected = selection_->module;
			selected.holds<Animatable>()
			    ? draw_frame(selected.get<Animatable>())
			    : display.display_module(engine, selection_->pos);
		}
	}
	};
	display.render_frame();
}

const ModuleBankEntry &App::bank_entry(ModulePosition bank_pos) {
	const auto bank_index = bank_pos.value - config::bank_start_idx;
	return module_bank[(bank_index + bank_window_) % module_bank.size()];
}

void App::rotate_module_bank(std::int8_t amt) {
	constexpr static int max = module_bank.size();
	const int next =
	    (static_cast<int>(bank_window_) + static_cast<int>(amt) + max) % max;
	bank_window_ = static_cast<size_t>(next);
}

void App::select_module(ModuleView module, ModulePosition pos) {
	if (!selection_locked_) {
		selection_.emplace(ModuleSelection{module, pos});
	}
}

void App::reset_selection() {
	if (!selection_locked_) {
		selection_.reset();
	}
}

bool App::handle_patch_modules_action(ModulePosition dst_pos,
                                      std::uint32_t evt_time) {
	if (!patch_modules_action.is_started) {
		return false;
	}

	const auto src_pos = patch_modules_action.src_pos;
	if (src_pos == dst_pos) {
		reset(patch_modules_action);
		return false;
	}

	if (!patch_modules_action.timeout(evt_time)) {
		// TODO: port selection
		if (!engine.connection_exists(src_pos, dst_pos)) {
			if (engine.connect_first(src_pos, dst_pos)) {
				const auto c = engine.connections().back();
				display_state_ = DisplayState::DIALOG;
				display.display_patch(engine, src_pos, c.output_idx, dst_pos,
				                      c.input_idx);
				draw_all_connections();
			}
		} else {
			const auto c = get_connection(src_pos, dst_pos);
			engine.disconnect_first(src_pos, dst_pos);

			display.clear_led_grid();
			display_state_ = DisplayState::DIALOG;
			display.display_unpatch(engine, src_pos, c.output_idx, dst_pos,
			                        c.input_idx);
			draw_all_connections();
		}
	}
	selection_.reset();
	reset(patch_modules_action);
	return true;
}

void App::handle_create_module_action(ModulePosition new_pos) {
	const auto module_type = module_bank[create_module_action.bank_index].type;

	if (create_module(module_type, new_pos)) {
		select_module(engine.get_module(new_pos), new_pos);
	} else {
		selection_.reset();
	}
	reset(create_module_action);
}

void App::handle_keyboard_mode_input(std::uint16_t key_num) {
	constexpr static auto kbd_start = 16U;
	constexpr static auto kbd_end = 56U;
	if (key_num < kbd_start || key_num >= kbd_end) {
		return;
	}

	const auto c = ui::KeyboardElement::key_label(key_num - kbd_start);
	auto is_key = [c](const char *str) { return strcmp(c, str) == 0; };

	if (is_key(">")) {
		const char *filename = keyboard_input_buffer_.data();
		save_patch(filename);
		app_state_ = State::VIEW;
		display_state_ = DisplayState::DIALOG;
		display.clear_screen();
		display.draw_screen<ui::Dialog>("Saved patch: ", filename, 0xFFFF00);
		display.clear_led_grid();
		draw_all_connections();

		keyboard_input_buffer_ = "";
		return;
	} else if (is_key("X")) {
		keyboard_input_buffer_ = "";
		app_state_ = State::VIEW;
		display.clear_screen();
		display.clear_led_grid();
		draw_all_connections();
		return;
	} else if (is_key("del")) {
		keyboard_input_buffer_.pop_back();
	} else {
		keyboard_input_buffer_.append(c);
	}
	display.clear_screen();
	display.draw_screen<ui::KeyboardElement>(keyboard_input_buffer_.data());
}

void App::handle_load_patch() {
	// entering into a separate loop so we need these temporary event queues
	nst::inplace_vector<KnobEvent, 4U> temp_knob_queue;
	nst::inplace_vector<ButtonEvent, 4U> temp_button_queue;

	auto display_file = [](const char *name, std::size_t idx) {
		display.clear_screen();
		display.draw_screen<ui::DirectoryDisplayPage>(name, idx + 1);
		display.render_frame();
	};

	auto dir = SD.open("/", FILE_READ);
	if (!dir) {
		return;
	}

	std::size_t num_files{};
	sd_card::for_each_in_directory("/", [&num_files](File &file) {
		if (!file.isDirectory()) {
			++num_files;
		}
	});

	if (num_files == 0) {
		dir.close();
		return;
	}

	int file_idx{};
	char filename[limits::max_filename_len];
	bool result =
	    sd_card::get_file_at(dir, file_idx, filename, sizeof(filename));
	display_file(filename, file_idx);

	while (true) {
		knobs[0].poll(temp_knob_queue);
		buttons[config::load_button_num].poll(temp_button_queue);

		while (!temp_button_queue.is_empty()) {
			const auto evt = temp_button_queue.pop();

			if (evt.edge == ButtonEvent::Edge::PRESSED && result) {
				load_patch(filename);
				dir.close();
				return;
			}
		}

		bool changed{};
		while (!temp_knob_queue.is_empty()) {
			const auto delta = temp_knob_queue.pop().delta;
			file_idx = (file_idx + delta) % static_cast<int>(num_files);
			if (file_idx < 0) {
				file_idx += num_files;
			}
			changed = true;
		}

		if (changed &&
		    sd_card::get_file_at(dir, file_idx, filename, sizeof(filename))) {
			display_file(filename, file_idx);
		}
	}
}

void App::handle_keypad_press(KeypadEvent evt) {
	const auto key_num = evt.data.key_num;
	const auto pos = key_num_to_pos(key_num);
	const bool module_at_pos = is_in_module_grid(pos) && engine.has_module(pos);

	auto press = [](auto &m) { m.on_press(); };

	switch (app_state_) {
	case State::VIEW: {
		// dismiss any dialog on next keypad press
		if (display_state_ == DisplayState::DIALOG) {
			display_state_ = DisplayState::MODULE;
			display.clear_screen();
		}

		if (module_at_pos) {
			auto &module = engine.get_module(pos);
			nst::invoke_if<Pressable>(module, press);
			select_module(module, pos);
		} else {
			display.clear_screen();
			reset_selection();
		}
		break;
	}
	case State::EDIT: {
		// dismiss any dialog on next keypad press
		if (display_state_ == DisplayState::DIALOG) {
			display_state_ = DisplayState::MODULE;
			display.clear_screen();
		}

		if (is_in_module_bank(pos)) {
			reset_selection();
			draw_module_bank_entry(bank_entry(pos));
			start_create_module_action(pos, bank_window_);
			reset(patch_modules_action);
			reset(delete_module_action);
			break;
		}

		if (module_at_pos) {
			auto &module = engine.get_module(pos);
			nst::invoke_if<Pressable>(module, press);
			if (handle_patch_modules_action(pos, evt.time)) {
				return;
			}
			select_module(module, pos);
			start_delete_module_action(pos, evt.time);
			start_patch_modules_action(pos, evt.time);
			break;
		} else {
			reset(patch_modules_action);
			reset(delete_module_action);
			reset_selection();
		}

		if (create_module_action.is_started && is_in_module_grid(pos)) {
			handle_create_module_action(pos);
			reset(patch_modules_action);
			reset(delete_module_action);
			break;
		}
		break;
	}
	case State::KEYBOARD_INPUT: {
		handle_keyboard_mode_input(key_num);
		break;
	}
	};
}

void App::handle_delete_module_action(ModulePosition pos,
                                      std::uint32_t evt_time) {
	if (!delete_module_action.is_started) {
		return;
	}
	if (!delete_module_action.time_reached(evt_time) ||
	    delete_module_action.pos != pos) {
		reset(delete_module_action);
		return;
	}

	const auto type = engine.get_module_type(pos);
	switch (type.value) {
	case module_type<SequencerStep>.value:
		// steps only deleted when parent sequencer is deleted
		break;
	case module_type<KeyboardKey>.value:
		// key only deleted when parent keyboard is deleted
		break;
	default: {
		delete_module(pos);
		selection_.reset();
		reset(patch_modules_action); // may hold a position that's now empty

		display.clear_led_grid();
		display.clear_screen();
		draw_all_connections();
		break;
	}
	}
	selection_locked_ = false;
	reset(delete_module_action);
}

void App::handle_keypad_release(KeypadEvent evt) {
	const auto key_num = evt.data.key_num;
	const auto pos = key_num_to_pos(key_num);

	switch (app_state_) {
	case State::EDIT: {
		handle_delete_module_action(pos, evt.time);
	} // (fallthrough)
	case State::VIEW: {
		if (engine.has_module(pos)) {
			nst::invoke_if<Pressable>(engine.get_module(pos),
			                          [](auto &m) { m.on_release(); });
		}
		break;
	}
	default:
		break;
	}
}

void App::operator()(KeypadEvent evt) {
	switch (evt.data.state) {
	case KeypadEvent::State::PRESSED: {
		handle_keypad_press(evt);
		break;
	}
	case KeypadEvent::State::RELEASED: {
		handle_keypad_release(evt);
		break;
	}
	}
}

void App::operator()(KnobEvent evt) {
	if (!selection_) {
		rotate_module_bank(evt.delta);
		return;
	}
	auto module = selection_->module.get_if<Controllable>();
	if (!module) {
		return;
	}

	const auto pos = selection_->pos;
	const auto cc = ControlChange{evt.encoder_num, evt.delta};

	if (cc.index >= module->num_controls()) {
		return;
	}

	// key and step creation/deletion. return early on failure so as to not
	// update the length parameter
	const auto type = engine.get_module_type(pos);
	if (type == module_type<Sequencer> && cc.index == 0) {
		if (!change_sequencer_length(pos, evt.delta)) {
			return;
		}
	} else if (type == module_type<Keyboard> && cc.index == 0) {
		if (!change_keyboard_length(pos, evt.delta)) {
			return;
		}
	}
	display.update_module_ctrl(pos, cc.index, module->change_control(cc));
}

void App::operator()(ButtonEvent evt) {
	switch (evt.edge) {
	case ButtonEvent::Edge::PRESSED: {
		switch (evt.button_num) {
		case config::mode_button_num: {
			if (app_state_ == State::EDIT) {
				app_state_ = State::VIEW;
				display.clear_module_bank();
			} else if (app_state_ == State::VIEW) {
				app_state_ = State::EDIT;
			}
			break;
		}

		case config::save_button_num: {
			app_state_ = State::KEYBOARD_INPUT;
			display_state_ = DisplayState::DIALOG;

			display.clear_led_grid();
			display.clear_screen();
			display.draw_led_keyboard();
			display.draw_screen<ui::KeyboardElement>("Save as: ");
			break;
		}

		case config::load_button_num: {
			selection_.reset();
			reset(delete_module_action);
			reset(patch_modules_action); // these are invalid after a new
			                             // patch is loaded, so reset them
			handle_load_patch();
			break;
		}

		case config::shift_button_num: {
			selection_locked_ = !selection_locked_;
			break;
		}

		default:
			break;
		}
	}
	case ButtonEvent::Edge::RELEASED:
		break;
	}
}

} // namespace sndbx