#ifndef SANDBOX_APP_HPP_
#define SANDBOX_APP_HPP_

#include "engine/module_position.hpp"
#include "engine/module_view.hpp"
#include "event.hpp"
#include "module_bank.hpp"

namespace sndbx::app {

void init();
void loop();

} // namespace sndbx::app

namespace sndbx {

class App {
  public:
	void operator()(KeypadEvent evt);
	void operator()(KnobEvent evt);
	void operator()(ButtonEvent evt);
	void update();

  private:
	enum class State { EDIT, VIEW, KEYBOARD_INPUT } app_state_;
	std::size_t
	    bank_window_{}; // the index into the module bank that should be
	                    // displayed in the bottom left corner. bank can rotate
	struct ModuleSelection {
		ModuleView module;
		ModulePosition pos;
	};
	std::optional<ModuleSelection> selection_{};
	std::optional<ModuleView> displaying_module_{};
	nst::inplace_string<24> keyboard_input_buffer_{};
	bool selection_locked_{};

	void handle_keypad_press(KeypadEvent evt);
	void handle_keypad_release(KeypadEvent evt);

	void select_module(ModuleView module, ModulePosition pos);
	void reset_selection();

	void rotate_module_bank(std::int8_t amt);

	void display_module_bank();

	void handle_create_module_action(ModulePosition new_pos);
	void handle_patch_modules_action(ModulePosition dst_pos,
	                                 std::uint32_t evt_time);
	void handle_delete_module_action(ModulePosition pos,
	                                 std::uint32_t evt_time);

	const ModuleBankEntry &bank_entry(ModulePosition bank_pos);
};

} // namespace sndbx

#endif