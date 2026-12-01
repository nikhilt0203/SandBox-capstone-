#ifndef SANDBOX_APP_HPP_
#define SANDBOX_APP_HPP_

#include <nst/span.hpp>

#include "display_engine.hpp"
#include "engine.hpp"
#include "event.hpp"
#include "modules/factory/module_bank.hpp"

namespace sndbx::app {

void init();
void loop();

} // namespace sndbx::app

namespace sndbx {

// interpret user input events
class App {
  public:
	void update();

	void operator()(KeypadEvent evt);
	void operator()(KnobEvent evt);
	void operator()(ButtonEvent evt);

  private:
	enum class State { EDIT, VIEW } app_state_;
	std::size_t bank_window_{};
	struct ModuleSelection {
		ModuleView module;
		ModulePosition pos;
	};
	std::optional<ModuleSelection> selection_{};
	std::optional<ModuleView> displaying_module_{};
	bool selection_locked_{};

	void handle_keypad_press(KeypadEvent evt);
	void handle_keypad_release(KeypadEvent evt);

	void select_module(ModuleView module, ModulePosition pos);
	void reset_selection();

	void rotate_module_bank(std::int8_t amt);

	void display_module_bank();

	void delete_module(ModulePosition pos);

	void handle_create_module_action(ModulePosition new_pos);
	void handle_patch_modules_action(ModulePosition dst_pos, std::uint32_t evt_time);
    void handle_delete_module_action(ModulePosition pos, std::uint32_t evt_time);
};

} // namespace sndbx

#endif