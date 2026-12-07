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
#include "sandbox_logo_bitmap.hpp"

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
static DisplayEngine display_engine{keypad.multitrellis()};

//******************************************************************************
//
/**/ static App application; // Application instance
//
//******************************************************************************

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
void app::init() {
	// Serial.begin(115200);

	if (!sd_card::init()) {
		Serial.println("SD card failed.");
	}

	audio::allocate_blocks();
	audio::enable_audio_shield(0.1);

	ui::clear_and_draw<ui::Bitmap>(
	    display_engine.screen(), logo_bitmap, limits::screen_width_px,
	    limits::screen_height_px, std::uint16_t{0}, std::uint16_t{0});
}

// Main loop
void app::loop() {
	update_input_devices();
	process_events();
	application.update();
}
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
		ui::clear_and_draw<ui::ErrorDisplay>(display_engine.screen(),
		                                     msg.data());
	}
}

static void populate_ctrl_vals(Controllable &module, ModulePosition pos) {
	for (std::size_t i{}; i < module.num_controls(); ++i) {
		const ControlChange dummy{i, 0};
		display_engine.update_module_ctrl(pos, i, module.change_control(dummy));
	}
}

static bool create_module(ModuleType type, ModulePosition pos) {
	auto result = engine.create_module(type, pos);
	if (!result) {
		display_error(result.error());
		return false;
	}
	nst::invoke_if<Displayable>(*result, [pos](const auto &module) {
		display_engine.add_module(module, pos);
	});
	nst::invoke_if<Controllable>(*result, [pos](auto &module) {
		// initialize control values
		populate_ctrl_vals(module, pos);
	});
	return true;
}

static void delete_module(ModulePosition pos) {
	if (engine.get_module_type(pos) == module_type<Sequencer>) {
		for (const auto [_, pos] : engine.sequencer_data(pos).steps) {
			display_engine.reset(pos);
		}
	}
	engine.delete_module(pos);
	display_engine.reset(pos);
}

static void draw_frame(const Animatable &m) {
	m.draw(display_engine.screen().current_frame());
}

static void draw_all_connections() {
	for (const auto &c : engine.connections()) {
		const auto src_pos = c.src_pos;

		const auto path_color = [src_pos]() {
			const auto d = engine.get_module(src_pos).get_if<Displayable>();
			return d ? (d->led_color() * 0.08f) // dimmer source module color
			         : nst::teensy::ColorRGB{0x111111};
		}();
		display_engine.draw_connection(src_pos, c.dst_pos, path_color);
	}
}

static void draw_module_bank(std::size_t window_start) {
	for (std::size_t i{}; i < limits::grid_cols; ++i) {
		if (i >= module_bank.size()) {
			return;
		}
		const auto bank_idx = (window_start + i) % module_bank.size();
		display_engine.draw_led(config::bank_start_idx + i,
		                        module_bank[bank_idx].color);
	}
}

static void clear_module_bank() {
	for (std::size_t i{config::bank_start_idx}; i < limits::grid_size; ++i) {
		display_engine.draw_led(i, 0);
	}
}

static void draw_module_bank_entry(const ModuleBankEntry &e) {
	ui::clear_and_draw<ui::BankDisplayPage>(display_engine.screen(), e.name,
	                                        e.description, e.color);
}

static void draw_keyboard() {
	using namespace nst::teensy;
	constexpr static auto key_color = ColorRGB{0x000606};
	constexpr static auto lighter_key_color = ColorRGB{0x008888};
	constexpr static auto number_key_color = ColorRGB{0x080808};
	constexpr static auto backspc_key_color = ColorRGB{0x060626};
	constexpr static auto enter_key_color = ColorRGB{0x008F00};
	constexpr static auto esc_key_color = ColorRGB{0x8F0000};

	constexpr static auto num_keys = 40U;
	for (std::size_t key{}; key < num_keys; ++key) {
		const auto color = [key]() {
			if (key >= 26 && key < 37) {
				return number_key_color;
			}
			switch (key) {
			case 37:
				return backspc_key_color;
			case 38:
				return enter_key_color;
			case 39:
				return esc_key_color;
			}
			return (key % 2 == 0) ? lighter_key_color : key_color;
		}();

		display_engine.draw_led(limits::grid_cols * 2 + key, color);
	}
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

// for all modules, call f with their position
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
					module.deserialize(patch_file);
				});

				nst::invoke_if<Controllable>(m, [pos](auto &module) {
					populate_ctrl_vals(module, pos);
				});
				if (type == module_type<Sequencer>) {
					sequencer_pos = pos;
				}
			}
		}
		// if (strncmp(line, "steps:", 6) == 0) {
		// 	std::from_chars(line + 6, line + len, value);
		// 	for (std::uint8_t n{}; n < value; ++n) {
		//         change_sequencer_length(sequencer_pos, 1);
		//     }
		// }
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

static bool save_patch(const char *path) {
	SD.remove(path);
	auto file = SD.open(path, FILE_WRITE);
	if (!file) {
		return false;
	}

	file.println("modules:");

	for_all_modules([&file](ModulePosition pos) {
		const auto type = engine.get_module_type(pos);
		// header
		file.printf("pos: %d\n", pos.value);
		file.printf("type: %d\n", type.value);

		if (type == module_type<Sequencer>) {
			file.printf("steps: %d\n", engine.sequencer_data(pos).steps.size());
		}

		// per-module data
		if (auto module = engine.get_module(pos).get_if<Serializable>()) {
			module->serialize(file);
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
	return true;
}

static void load_patch(const char *path) {
	auto patch_file = SD.open(path, FILE_READ);
	if (!patch_file) {
		return;
	}
	for_all_modules([](auto pos) { delete_module(pos); });
	display_engine.led_grid().clear();

	load_modules(patch_file);
	load_connections(patch_file);
	draw_all_connections();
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
		return now_ms - time_started > 1500;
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
	start(delete_module_action, time);
	delete_module_action.pos = delete_pos;
}

} // namespace

// runs after input events are processed
void App::update() {
	if (app_state_ == State::KEYBOARD_INPUT) {

	} else {
		display_engine.draw_modules();
		if (selection_) {
			const auto &selected = selection_->module;
			selected.holds<Animatable>()
			    ? draw_frame(selected.get<Animatable>())
			    : display_engine.display_module(engine, selection_->pos);
		}
		if (app_state_ == State::EDIT) {
			draw_module_bank(bank_window_);
		}
	}

	display_engine.render_frame();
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

void App::handle_patch_modules_action(ModulePosition dst_pos,
                                      std::uint32_t evt_time) {
	if (!patch_modules_action.is_started) {
		return;
	}

	const auto src_pos = patch_modules_action.src_pos;
	if (src_pos == dst_pos) {
		return;
	}

	if (!patch_modules_action.timeout(evt_time)) {
		Serial.printf("handling patch action between %d and %d\n",
		              src_pos.value, dst_pos.value);
		if (!engine.connection_exists(src_pos, dst_pos)) {
			engine.connect_first(src_pos, dst_pos);
		} else {
			engine.disconnect_first(src_pos, dst_pos);
			display_engine.led_grid().clear();
		}
		draw_all_connections();
	}
	reset(patch_modules_action);
}

bool change_sequencer_length(ModulePosition seq_pos, int delta) {
	if (delta > 0) {
		auto step_pos = engine.add_sequencer_step(seq_pos);
		if (!step_pos) {
			return false;
		}
		display_engine.add_module(
		    engine.get_module(*step_pos).get<Displayable>(), *step_pos);
		return true;
	} else if (delta < 0) {
		auto step_pos = engine.remove_sequencer_step(seq_pos);
		if (!step_pos) {
			return false;
		}
		display_engine.reset(*step_pos);
		display_engine.led_grid().clear();
		draw_all_connections();
		return true;
	}
	return false;
}

void App::handle_create_module_action(ModulePosition new_pos) {
	Serial.println("handling create action");
	const auto module_type = module_bank[create_module_action.bank_index].type;

	if (create_module(module_type, new_pos)) {
		select_module(engine.get_module(new_pos), new_pos);
	} else {
		selection_.reset();
	}
	reset(create_module_action);
}

void App::handle_keypad_press(KeypadEvent evt) {
	const auto key_num = evt.data.key_num;
	const auto pos = key_num_to_pos(key_num);
	const bool module_at_pos = is_in_module_grid(pos) && engine.has_module(pos);

	auto press = [](Pressable &m) { m.on_rising_edge(); };

	switch (app_state_) {
	case State::VIEW: {
		if (module_at_pos) {
			auto &module = engine.get_module(pos);
			nst::invoke_if<Pressable>(module, press);
			select_module(module, pos);
		} else {
			display_engine.screen().clear();
			reset_selection();
		}
		break;
	}
	case State::EDIT: {
		if (is_in_module_bank(pos)) {
			reset_selection();
			draw_module_bank_entry(bank_entry(pos));
			start_create_module_action(pos, bank_window_);
			reset(patch_modules_action);
			reset(delete_module_action);
			break;
		}

		if (module_at_pos) {
			// does nothing if patch action not already started
			handle_patch_modules_action(pos, evt.time);

			auto &module = engine.get_module(pos);
			nst::invoke_if<Pressable>(module, press);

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
		constexpr static auto kbd_start = 16U;
		constexpr static auto kbd_end = 56U;
		if (key_num >= kbd_start && key_num < kbd_end) {
			keyboard_input_buffer_.append(
			    ui::KeyboardElement::key_label(key_num - kbd_start));
		}
		Serial.println(keyboard_input_buffer_.data());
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
	default: {
		delete_module(pos);
		reset_selection();
		reset(patch_modules_action); // may hold a position that's now empty

		display_engine.led_grid().clear();
		display_engine.screen().clear();
		draw_all_connections();
		break;
	}
	};
	reset(delete_module_action);
}

void App::handle_keypad_release(KeypadEvent evt) {
	const auto key_num = evt.data.key_num;
	const auto pos = key_num_to_pos(key_num);

	if (engine.has_module(pos)) {
		nst::invoke_if<Pressable>(engine.get_module(pos),
		                          [](auto &m) { m.on_falling_edge(); });
	}

	handle_delete_module_action(pos, evt.time);
}

void App::operator()(KeypadEvent evt) {
	Serial.println(evt.data.key_num);
	switch (evt.data.state) {
	case KeypadEvent::State::PRESSED: {
		handle_keypad_press(evt);
		break;
	}
	case KeypadEvent::State::RELEASED: {
		handle_keypad_release(evt);
		break;
	}
	};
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
	} else if (engine.get_module_type(pos) == module_type<Sequencer> &&
	           cc.index == 0) {
		if (!change_sequencer_length(pos, evt.delta)) {
			return;
		}
	}
	display_engine.update_module_ctrl(pos, cc.index,
	                                  module->change_control(cc));
}

void App::operator()(ButtonEvent evt) {
	switch (evt.edge) {
	case ButtonEvent::Edge::PRESSED: {
		switch (evt.button_num) {
		case config::mode_button_num: {
			if (app_state_ == State::EDIT) {
				app_state_ = State::VIEW;
				clear_module_bank();
			} else if (app_state_ == State::VIEW) {
				app_state_ = State::EDIT;
			}
			break;
		}

		case config::save_button_num: {
			// app_state_ = State::KEYBOARD_INPUT;
			// display_engine.led_grid().clear();
			// draw_keyboard();
			save_patch("hi");
			break;
		}

		case config::load_button_num: {
			reset_selection();
			reset(delete_module_action);
			reset(patch_modules_action); // these are invalid after a new patch
			                             // is loaded, so reset them
			load_patch("hi");
			break;
		}

		case config::shift_button_num: {
			selection_locked_ = !selection_locked_;
			break;
		}

		default:
			break;
		};
	}
	case ButtonEvent::Edge::RELEASED:
		break;
	};
}

} // namespace sndbx