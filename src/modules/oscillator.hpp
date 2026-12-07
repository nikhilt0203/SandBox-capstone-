#ifndef SANDBOX_OSCILLATOR_HPP_
#define SANDBOX_OSCILLATOR_HPP_

#include "audio/audio_trigger.hpp"
#include "engine/module_lib.hpp"

namespace sndbx {
class Oscillator;

template <>
inline constexpr auto module_info<Oscillator> =
    ModuleDisplayInfo{"oscillator",
                      "outputs a continous waveform modulated by an fm input",
                      {"coarse", "fine", "fm", "wave"},
                      {"fm", "wv"},
                      {"out"},
                      0x00FF00};

class Oscillator : public Patchable,
                   public Controllable,
                   public Displayable,
                   public Serializable {
	using Self = Oscillator;

  public:
	Oscillator() : Patchable{2, 1}, Controllable{4} { init_synth(); }

	bool link(AudioGraph &graph) override;
	void unlink(AudioGraph &graph) override;
	AudioPoint patch_point(ModulePort port) const override;

	float change_control(ControlChange cc) override;

	const ModuleDisplayInfo &display_info() const override {
		return module_info<Self>;
	}

	ColoredText display_text() const override;
	nst::teensy::ColorRGB led_color() const override;

	void trigger(AudioEdge e);

	void serialize(File &file) const {
		save_params(file, frequency_, fine_tune_offset_, fm_depth_,
		            waveform_idx_);
	}

	void deserialize(File &file) {
		load_params(file, frequency_, fine_tune_offset_, fm_depth_,
		            waveform_idx_);
		update_frequency();
		update_fm_depth();
		update_waveform();
	}

  protected:
	void init_synth();
	void update_frequency();
	void update_fm_depth();
	void update_waveform();

	constexpr static auto coarse_ctrl =
	    ModuleControl{curves::frequency_curve, &Self::update_frequency};

	constexpr static auto fine_ctrl =
	    ModuleControl{curves::linear<int>, &Self::update_frequency};

	constexpr static auto fm_ctrl = ModuleControl{
	    curves::linear<float, nst::percent<25>>, &Self::update_fm_depth};

	constexpr static auto waveform_ctrl =
	    ModuleControl{curves::linear<int>, &Self::update_waveform};

	AudioSynthWaveformModulated synth_;
	AudioTriggerInput<Self> waveform_trig_{*this};
	nst::teensy::AudioID synth_id_;
	nst::teensy::AudioID waveform_trig_id_;

	ModuleParameter<float> frequency_{0.01f, 18000.0f, 440.0f};
	ModuleParameter<int> fine_tune_offset_{-50, 50, 0};
	ModuleParameter<float> fm_depth_{0.0f, 12.0f, 8.25f};
	ModuleParameter<int, WrapAtBounds> waveform_idx_{0, 6, 0};
};

} // namespace sndbx

#endif