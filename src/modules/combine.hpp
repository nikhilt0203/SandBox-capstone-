#ifndef SANDBOX_DIGITAL_COMBINE_HPP_
#define SANDBOX_DIGITAL_COMBINE_HPP_

#include "engine/module_lib.hpp"

namespace sndbx {
class DigitalCombine;

template <>
inline constexpr auto module_info<DigitalCombine> =
    ModuleDisplayInfo{"combine", "combine 2 signals with digital logic",
                      {"mode"},  {"A", "B"},
                      {"out"},   0x88FF09};

class DigitalCombine : public Patchable,
                       public Controllable,
                       public Displayable,
                       public Serializable {
  public:
	DigitalCombine()
	    : Patchable{2, 1}, Controllable{1},
	      Displayable{module_info<DigitalCombine>} {}

	bool link(AudioGraph &graph) override {
		return audio::register_devices(graph, {&combine_, combine_id_});
	}

	void unlink(AudioGraph &graph) override { graph.remove(combine_id_); }

	AudioPoint patch_point(ModulePort port) const override {
		return {combine_id_, port.index};
	}

	float change_control(ControlChange cc) override {
		assert(cc.index == 0);
		return mode_ctrl.change(*this, mode_, cc.delta);
	}

	void save(File &file) const override { save_params(file, mode_); }
	void load(File &file) override {
		load_params(file, mode_);
		update_combine_mode();
	}

  private:
	void update_combine_mode() { combine_.setCombineMode(mode_); }

	AudioEffectDigitalCombine combine_;
	nst::teensy::AudioID combine_id_;

	ModuleParameter<int, WrapAtBounds> mode_{0, 4, 0};

	constexpr static auto mode_ctrl = ModuleControl{
	    curves::linear<int>, &DigitalCombine::update_combine_mode};
};

} // namespace sndbx

#endif