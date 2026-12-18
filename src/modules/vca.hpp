#ifndef SANDBOX_VCA_HPP_
#define SANDBOX_VCA_HPP_

#include "audio/audio_effect_vca.hpp"
#include "engine/module_lib.hpp"

namespace sndbx {
class VCA;

template <>
inline constexpr auto module_info<VCA> =
    ModuleDisplayInfo{"vca",          "modulate amplitude of the input signal.",
                      {"gain", "cv"}, {"in", "cv"},
                      {"out"},        0x591A35};

class VCA : public Patchable,
            public Controllable,
            public Displayable,
            public Serializable {
  public:
	VCA() : Patchable{2, 1}, Controllable{2}, Displayable{module_info<VCA>} {}

	bool link(AudioGraph &graph) override {
		return audio::register_devices(graph, {&device_, device_id_});
	}

	void unlink(AudioGraph &graph) override { graph.remove(device_id_); }

	AudioPoint patch_point(ModulePort port) const override {
		return audio::make_patch_point(device_id_, port.index);
	}

	float change_control(ControlChange cc) override {
		switch (cc.index) {
		case 0:
			return gain_ctrl.change(*this, gain_, cc.delta);
		case 1:
			return cv_amt_ctrl.change(*this, cv_amt_, cc.delta);
		}
		nst::unreachable();
	}

	void save(File &file) const override { save_params(file, gain_, cv_amt_); }
	void load(File &file) override {
		load_params(file, gain_, cv_amt_);
		update_gain();
		update_cv_amt();
	}

  private:
	void update_gain() { device_.gain(gain_); }
	void update_cv_amt() { device_.cv_amount(cv_amt_); }

	AudioEffectVCA device_;
	nst::teensy::AudioID device_id_;

	ModuleParameter<float> gain_{0.0f, 1.0f, 0.5f};
	ModuleParameter<float> cv_amt_{0.0f, 1.0f, 0.5f};

	constexpr static auto gain_ctrl =
	    ModuleControl{curves::gain_curve, &VCA::update_gain};

	constexpr static auto cv_amt_ctrl = ModuleControl{
	    curves::linear<float, nst::percent<8>>, &VCA::update_cv_amt};
};

} // namespace sndbx

#endif