#ifndef SANDBOX_SEQUENCER_HPP_
#define SANDBOX_SEQUENCER_HPP_

#include "audio/audio_trigger.hpp"
#include "audio/audio_trigger_out.hpp"
#include "engine/module_lib.hpp"

namespace sndbx {
class Sequencer;
class SequencerStep;

template <>
inline constexpr auto module_info<Sequencer> =
    ModuleDisplayInfo{"sequencer",
                      "outputs dc. triggered by input signal",
                      {"steps", "thresh", "slide"},
                      {"trg"},
                      {"out", "trg"},
                      0xFFFF00};

class Sequencer : public Patchable,
                  public Controllable,
                  public Displayable,
                  public Serializable {
  public:
	Sequencer()
	    : Patchable{1, 1}, Controllable{3},
	      Displayable{module_info<Sequencer>} {}

	bool link(AudioGraph &graph) override;
	void unlink(AudioGraph &graph) override;
	AudioPoint patch_point(ModulePort port) const override;

	float change_control(ControlChange cc) override;

	void trigger(AudioEdge e);

	void save(File &file) const override;
	void load(File &file) override;

	void add_step(SequencerStep *s);
	void remove_step();

	constexpr static auto max_steps = 32U;

  private:
	void next_step();
	void update_threshold();

	nst::inplace_vector<SequencerStep *, max_steps> steps_;
	std::size_t cur_step_{};

	AudioSynthWaveformDc dc_out_;
	nst::teensy::AudioID dc_out_id_;

	AudioTriggerInput<Sequencer> trig_in_{*this};
	nst::teensy::AudioID trig_in_id_;

	AudioTriggerOutput trig_out_;
	nst::teensy::AudioID trig_out_id_;

	ModuleParameter<std::size_t> num_steps_{0, max_steps, 0};
	ModuleParameter<float> threshold_{0.0f, 1.0f, 0.25f};
	ModuleParameter<float> slide_ms_{0.0f, 100.0f, 0.0f};

	constexpr static auto threshold_ctrl = ModuleControl{
	    curves::linear<float, nst::percent<8>>, &Sequencer::update_threshold};
};

template <>
inline constexpr auto module_info<SequencerStep> =
    ModuleDisplayInfo{"step", "", {"value"}, {}, {}, 0xFFFF00};

class SequencerStep : public Controllable, public Displayable {
  public:
	SequencerStep()
	    : Controllable{1}, Displayable{module_info<SequencerStep>} {}

	float change_control(ControlChange cc) override;
	nst::teensy::ColorRGB led_color() const override;

	void on();
	void off();

	float amplitude() const;
	void set_amplitude(float value);

  private:
	ModuleParameter<float> amplitude_{0.0f, 1.0f, 0.0f};
	nst::teensy::ColorRGB led_color_{display_info().color};
	bool on_{};
};
} // namespace sndbx

#endif