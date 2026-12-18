#ifndef SANDBOX_REVERB_HPP_
#define SANDBOX_REVERB_HPP_

#include "audio/audio_effect_vca.hpp"
#include "engine/module_lib.hpp"

namespace sndbx {
class Reverb;

template <>
inline constexpr auto module_info<Reverb> =
    ModuleDisplayInfo{"reverb",         "stereo reverb effect.",
                      {"size", "damp"}, {"in"},
                      {"L", "R"},       0x764589};

class Reverb : public Patchable,
               public Controllable,
               public Displayable,
               public Serializable {
  public:
	Reverb()
	    : Patchable{1, 2}, Controllable{2}, Displayable{module_info<Reverb>} {}

	bool link(AudioGraph &graph) override {
		return audio::register_devices(graph, {&reverb_, reverb_id_});
	}

	void unlink(AudioGraph &graph) override { graph.remove(reverb_id_); }

	AudioPoint patch_point(ModulePort port) const override {
		return {reverb_id_, port.index};
	}

	float change_control(ControlChange cc) override {
		switch (cc.index) {
		case 0:
			return size_ctrl.change(*this, size_, cc.delta);
		case 1:
			return damping_ctrl.change(*this, damping_, cc.delta);
		}
		nst::unreachable();
	}

	void save(File &file) const override { save_params(file, size_, damping_); }
	void load(File &file) override {
		load_params(file, size_, damping_);
		update_size();
		update_damping();
	}

  private:
	void update_size() { reverb_.roomsize(size_); }
	void update_damping() { reverb_.damping(damping_); }

	AudioEffectFreeverb reverb_;
	nst::teensy::AudioID reverb_id_;

	ModuleParameter<float> size_{0.0f, 1.0f, 0.5f};
	ModuleParameter<float> damping_{0.0f, 1.0f, 0.5f};

	constexpr static auto curve = curves::linear<float, nst::percent<8>>;

	constexpr static auto size_ctrl =
	    ModuleControl{curve, &Reverb::update_size};

	constexpr static auto damping_ctrl =
	    ModuleControl{curve, &Reverb::update_damping};
};

} // namespace sndbx

#endif