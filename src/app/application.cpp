#include "application.hpp"

#include <algorithm>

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
void update_input_devices() {
	keypad.poll();
	for (auto &knob : knobs) {
		knob.poll(event_queue);
	}
	for (auto &button : buttons) {
		button.poll(event_queue);
	}
}

// Empty the queue and give events to the app
void process_events() {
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
// Give the display engine the initial values of a Controllable module's params
void populate_ctrl_vals(Controllable &c, ModulePosition pos) {
	for (std::size_t i{}; i < c.num_controls(); ++i) {
		const ControlChange dummy{i, 0};
		display_engine.update_module_ctrl(pos, i, c.change_control(dummy));
	}
}

void draw_module_bank(std::size_t window_start) {
	for (std::size_t i{}; i < limits::grid_cols; ++i) {
		if (i >= module_bank.size()) {
			return;
		}
		const auto bank_idx = (window_start + i) % module_bank.size();
		display_engine.draw_led(config::bank_start_idx + i,
		                        module_bank[bank_idx].name.color);
	}
}

void clear_module_bank() {
	for (std::size_t i{config::bank_start_idx}; i < limits::grid_size; ++i) {
		display_engine.draw_led(i, 0);
	}
}

void display_error(sndbx::Error e) {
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

bool create_module(ModuleType type, ModulePosition pos) {
	auto result = engine.create_module(type, pos);
	if (!result) {
		display_error(result.error());
		return false;
	}
	nst::invoke_if<Displayable>(*result, [pos](const auto &module) {
		display_engine.add_module(module, pos);
	});
	nst::invoke_if<Controllable>(
	    *result, [pos](auto &module) { populate_ctrl_vals(module, pos); });
	return true;
}

void draw_all_connections() {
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

} // namespace

void draw_frame(const Animatable &m) {
	m.draw(display_engine.screen().current_frame());
}

// runs after input events are processed
void App::update() {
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
	display_engine.render_frame();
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

void App::delete_module(ModulePosition pos) {
	engine.delete_module(pos);
	display_engine.reset(pos);
}

struct TimedAction {
	std::uint32_t time_started{};
	bool is_started{};
};

void start(TimedAction &action, std::uint32_t time) {
	action.time_started = time;
	action.is_started = true;
}

void reset(TimedAction &action) {
	action.is_started = false;
	action.time_started = 0;
}

struct : TimedAction {
	std::size_t bank_index;
} create_module_action{};

struct : TimedAction {
	ModulePosition src_pos;
	bool timeout(std::uint32_t now_ms) { return now_ms - time_started > 1500; }
} patch_modules_action{};

struct : TimedAction {
	ModulePosition pos;
	bool time_reached(std::uint32_t now_ms) {
		return now_ms - time_started > 1500;
	}
} delete_module_action{};

bool is_in_module_grid(ModulePosition pos) {
	return pos.value < config::bank_start_idx;
}

bool is_in_module_bank(ModulePosition pos) {
	return pos.value >= config::bank_start_idx;
}

void start_create_module_action(ModulePosition bank_pos,
                                std::size_t bank_start) {
	start(create_module_action, 0);
	const auto bank_index = bank_pos.value - config::bank_start_idx;
	create_module_action.bank_index =
	    (bank_index + bank_start) % module_bank.size();
}

// does nothing if action is already started
void start_patch_modules_action(ModulePosition src_pos, std::uint32_t time) {
	if (patch_modules_action.is_started) {
		return;
	}
	start(patch_modules_action, time);
	patch_modules_action.src_pos = src_pos;
}

void start_delete_module_action(ModulePosition delete_pos, std::uint32_t time) {
	start(delete_module_action, time);
	delete_module_action.pos = delete_pos;
}

class DefaultModuleDisplay : public Displayable {
  public:
	const ModuleDisplayInfo &display_info() const override {
		return default_module_info;
	}
};

static DefaultModuleDisplay default_displayable;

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

const ModuleBankEntry &App::bank_entry(ModulePosition bank_pos) {
	const auto bank_index = bank_pos.value - config::bank_start_idx;
	return module_bank[(bank_index + bank_window_) % module_bank.size()];
}
void draw_module_bank_entry(const ModuleBankEntry &e) {
	const auto [text, color] = e.name;
	ui::clear_and_draw<ui::BankDisplayPage>(
	    display_engine.screen(), text.data(), e.description.data(), color);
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
	const auto pos = ModulePosition{key_num};
	const bool module_at_pos = is_in_module_grid(pos) && engine.has_module(pos);

	auto press = [](Pressable &m) { m.on_rising_edge(); };

	switch (app_state_) {
	case State::VIEW: {
		if (module_at_pos) {
			auto &module = engine.get_module(pos);
			nst::invoke_if<Pressable>(module, press);
			select_module(module, pos);
			break;
		} else {
			display_engine.screen().clear();
			reset_selection();
			break;
		}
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
	}
	};
}

auto module_name(ModulePosition pos) {
	auto &m = engine.get_module(pos);
	return m.holds<Displayable>()
	           ? m.get<Displayable>().display_info().name.text
	           : "unnamed";
}

void App::handle_delete_module_action(ModulePosition pos,
                                      std::uint32_t evt_time) {
	Serial.println("handling delete module action");
	if (!delete_module_action.is_started) {
		return;
	}
	if (delete_module_action.time_reached(evt_time) &&
	    delete_module_action.pos == pos) {
		delete_module(pos);
		reset_selection();
		reset(patch_modules_action); // may hold a position that's now empty

		display_engine.led_grid().clear();
		display_engine.screen().clear();
		draw_all_connections();
	}
	reset(delete_module_action);
}

void App::handle_keypad_release(KeypadEvent evt) {
	const auto pos = ModulePosition{evt.data.key_num};

	// last pressed module is in selection_
	if (selection_ && selection_->pos == pos) {
		nst::invoke_if<Pressable>(selection_->module,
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
	} else {
		nst::invoke_if<Controllable>(selection_->module, [this, evt](auto &m) {
			const auto control_idx = evt.encoder_num;
			if (control_idx >= m.num_controls()) {
				return;
			}
			const auto new_val =
			    m.change_control(ControlChange{control_idx, evt.delta});
			display_engine.update_module_ctrl(selection_->pos, control_idx,
			                                  new_val);
		});
	}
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
			break;
		}

		case config::load_button_num: {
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