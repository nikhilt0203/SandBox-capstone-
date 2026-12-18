#ifndef SANDBOX_MIXER_HPP_
#define SANDBOX_MIXER_HPP_

#include "engine/module_lib.hpp"

namespace sndbx {
class Mixer;

template <>
inline constexpr auto module_info<Mixer> =
    ModuleDisplayInfo{"mixer",
                      "mix up to 4 inputs.",
                      {"gain 1", "gain 2", "gain 3", "gain 4"},
                      {"1", "2", "3", "4"},
                      {"out"},
                      0x88FF09};

class Mixer : public Patchable,
              public Controllable,
              public Displayable,
              public Serializable {
	constexpr static auto num_channels = 4U;

  public:
	Mixer()
	    : Patchable{num_channels, 1}, Controllable{4},
	      Displayable{module_info<Mixer>} {}

	bool link(AudioGraph &graph) override;
	void unlink(AudioGraph &graph) override;
	AudioPoint patch_point(ModulePort port) const override;

	float change_control(ControlChange cc) override;
	void save(File &file) const override;
	void load(File &file) override;

  private:
	void update_gains();

	AudioMixer4 mixer_;
	nst::teensy::AudioID mixer_id_;

	constexpr static auto gain_param = ModuleParameter{0.0f, 1.0f, 0.5f};
	std::array<ModuleParameter<float>, num_channels> channel_gains_{
	    gain_param, gain_param, gain_param, gain_param};

	constexpr static auto gain_ctrl =
	    ModuleControl{curves::gain_curve, &Mixer::update_gains};
};

} // namespace sndbx

#endif