#ifndef SANDBOX_DC_GENERATOR_HPP_
#define SANDBOX_DC_GENERATOR_HPP_

#include "audio/audio_effect_vca.hpp"
#include "engine/module_lib.hpp"

namespace sndbx {
class DCGenerator;

template <>
inline constexpr auto module_info<DCGenerator> =
    ModuleDisplayInfo{"dc generator", "outputs a constant voltage.",
                      {"amplitude"},  {},
                      {"out"},        0xFF1A35};

class DCGenerator : public Patchable,
                    public Controllable,
                    public Displayable,
                    public Serializable {
  public:
	DCGenerator()
	    : Patchable{0, 1}, Controllable{1},
	      Displayable{module_info<DCGenerator>} {}

	bool link(AudioGraph &graph) override {
		return audio::register_devices(graph, {&dc_, dc_id_});
	}

	void unlink(AudioGraph &graph) override { graph.remove(dc_id_); }

	AudioPoint patch_point(ModulePort port) const override {
		return audio::map_module_port(port, audio::no_inputs, [this](auto out) {
			assert(out == 0);
			return audio::make_patch_point(dc_id_);
		});
	}

	float change_control(ControlChange cc) override {
		assert(cc.index == 0);
		return amplitude_ctrl.change(*this, amplitude_, cc.delta);
	}

	void save(File &file) const override { save_params(file, amplitude_); }
	void load(File &file) override {
		load_params(file, amplitude_);
		update_amplitude();
	}

  private:
	void update_amplitude() { dc_.amplitude(amplitude_); }

	AudioSynthWaveformDc dc_;
	nst::teensy::AudioID dc_id_;

	ModuleParameter<float> amplitude_{0.0f, 1.0f, 0.2f};

	constexpr static auto amplitude_ctrl = ModuleControl{
	    curves::linear<float, nst::percent<1>>, &DCGenerator::update_amplitude};
};

} // namespace sndbx

#endif