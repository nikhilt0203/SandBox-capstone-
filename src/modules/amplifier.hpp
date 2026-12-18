#ifndef SANDBOX_AMPLIFIER_HPP_
#define SANDBOX_AMPLIFIER_HPP_

#include "engine/module_lib.hpp"

namespace sndbx {
class Amplifier;


class Amplifier : public Patchable,
                  public Controllable,
                  public Displayable,
                  public Serializable {
  public:
	Amplifier()
	    : Patchable{1, 1}, Controllable{1},
	      Displayable{default_module_info} {}

	bool link(AudioGraph &graph) override {
		return audio::register_devices(graph, {&amp_, amp_id_});
	}

	void unlink(AudioGraph &graph) override { graph.remove(amp_id_); }

	AudioPoint patch_point(ModulePort port) const override {
		assert(port.index == 0);
		return audio::make_patch_point(amp_id_);
	}

	float change_control(ControlChange cc) override {
		assert(cc.index == 0);
		return gain_ctrl.change(*this, gain_, cc.delta);
	}

	void save(File &file) const override { save_params(file, gain_); }
	void load(File &file) override {
		load_params(file, gain_);
		update_gain();
	}

  private:
	void update_gain() { amp_.gain(gain_); }

	AudioAmplifier amp_;
	nst::teensy::AudioID amp_id_;

	ModuleParameter<float> gain_{0.0f, 5.0f, 1.0f};

	constexpr static auto gain_ctrl =
	    ModuleControl{curves::gain_curve, &Amplifier::update_gain};
};

} // namespace sndbx

#endif