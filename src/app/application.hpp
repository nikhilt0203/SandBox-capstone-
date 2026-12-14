#ifndef SANDBOX_APP_HPP_
#define SANDBOX_APP_HPP_

#include "engine/module_bank.hpp"
#include "engine/module_position.hpp"
#include "engine/module_view.hpp"
#include "event.hpp"
#include <nst/inplace_string.hpp>

namespace sndbx {

namespace app {
void init();
void loop();
} // namespace app

class App {
  public:
	void operator()(KeypadEvent evt);
	void operator()(KnobEvent evt);
	void operator()(ButtonEvent evt);
	void update();

  private:
	enum class State { EDIT, VIEW, KEYBOARD_INPUT } app_state_;
    enum class DisplayState { MODULE, DIALOG } display_state_;
	struct ModuleSelection {
		ModuleView module;
		ModulePosition pos;
	};
	std::size_t
	    bank_window_{}; // the index into the module bank that should be
	                    // displayed in the bottom left corner. bank can rotate

	std::size_t patch_file_idx_;
	std::optional<ModuleSelection> selection_{};
	bool selection_locked_{};

	nst::inplace_string<limits::max_filename_len> keyboard_input_buffer_{};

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

	void handle_keyboard_mode_input(std::uint16_t key_num);
	void handle_load_patch();

	const ModuleBankEntry &bank_entry(ModulePosition bank_pos);
};

} // namespace sndbx

#endif