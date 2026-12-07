#ifndef SANDBOX_SEQUENCER_HPP_
#define SANDBOX_SEQUENCER_HPP_

#include "audio/audio_trigger.hpp"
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
                      {"out"},
                      0xFFFF00};

class Sequencer : public Patchable,
                  public Controllable,
                  public Displayable,
                  public Serializable {
  public:
	Sequencer() : Patchable{1, 1}, Controllable{3} {}

	bool link(AudioGraph &graph) override;
	void unlink(AudioGraph &graph) override;
	AudioPoint patch_point(ModulePort port) const override;

	float change_control(ControlChange cc) override;
	const ModuleDisplayInfo &display_info() const override;
	void trigger(AudioEdge e);

	void add_step(SequencerStep *s);
	void remove_step();

	void serialize(File &file) const override;
	void deserialize(File &file) override;

	constexpr static auto max_steps = 32U;

  private:
	void next_step();
	void update_threshold();

	nst::inplace_vector<SequencerStep *, max_steps> steps_;
	std::size_t cur_step_{};

	AudioSynthWaveformDc dc_out_;
	AudioTriggerInput<Sequencer> trig_in_{*this};
	nst::teensy::AudioID trig_in_id_;
	nst::teensy::AudioID dc_out_id_;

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
	SequencerStep() : Controllable{1} {}

	void on();
	void off();
	float amplitude();
	float change_control(ControlChange cc) override;
	const ModuleDisplayInfo &display_info() const override;
	nst::teensy::ColorRGB led_color() const override;

  private:
	ModuleParameter<float> amplitude_{0.0f, 1.0f, 0.0f};
	bool on_{};
	nst::teensy::ColorRGB led_color_{display_info().color};
};
} // namespace sndbx

#endif