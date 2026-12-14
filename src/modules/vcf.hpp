#ifndef SANDBOX_VCF_HPP_
#define SANDBOX_VCF_HPP_

#include "audio/audio_effect_filter.hpp"
#include "engine/module_lib.hpp"

namespace sndbx {
class VCF;

template <>
inline constexpr auto module_info<VCF> =
    ModuleDisplayInfo{"vcf",
                      "applies a filter to the input signal.",
                      {"cutoff", "reso", "fm", "mode"},
                      {"in", "fm"},
                      {"out"},
                      0xFF00FF};

class VCF : public Patchable,
            public Controllable,
            public Displayable,
            public Serializable {
  public:
	VCF() : Patchable{2, 1}, Controllable{4}, Displayable{module_info<VCF>} {}

	bool link(AudioGraph &graph) override;
	void unlink(AudioGraph &graph) override;
	AudioPoint patch_point(ModulePort port) const override;

	float change_control(ControlChange cc) override;

	void save(File &file) const override;
	void load(File &file) override;

  private:
	void update_cutoff();
	void update_resonance();
	void update_fm_depth();
	void update_filter_mode();

	AudioFilter filter_;
	nst::teensy::AudioID filter_id_;

	ModuleParameter<float> cutoff_{0.0f, 18000.0f, 1000.0f};
	ModuleParameter<float> resonance_{0.0f, 5.0f, 1.0f};
	ModuleParameter<float> fm_depth_{0.0f, 7.0f, 5.0f};
	ModuleParameter<int> filter_mode_{0, 2, 0};

	constexpr static auto cutoff_ctrl =
	    ModuleControl{curves::frequency_curve, &VCF::update_cutoff};

	constexpr static auto resonance_ctrl = ModuleControl{
	    curves::linear<float, nst::percent<25>>, &VCF::update_resonance};

	constexpr static auto fm_depth_ctrl = ModuleControl{
	    curves::linear<float, nst::percent<25>>, &VCF::update_fm_depth};

	constexpr static auto filter_mode_ctrl =
	    ModuleControl{curves::linear<int>, &VCF::update_filter_mode};
};

} // namespace sndbx

#endif