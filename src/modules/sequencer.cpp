#include "sequencer.hpp"

namespace sndbx {

bool Sequencer::link(AudioGraph &graph) {
	return audio::register_devices(graph, {{&trig_in_, trig_in_id_},
	                                       {&dc_out_, dc_out_id_},
	                                       {&trig_out_, trig_out_id_}});
}

void Sequencer::unlink(AudioGraph &graph) {
	graph.remove(trig_in_id_);
	graph.remove(dc_out_id_);
	graph.remove(trig_out_id_);
}

AudioPoint Sequencer::patch_point(ModulePort port) const {
	return audio::map_module_port(
	    port,
	    [this](auto in) {
		    assert(in == 0);
		    return audio::make_patch_point(trig_in_id_);
	    },
	    [this](auto out) {
		    switch (out) {
		    case 0:
			    return audio::make_patch_point(dc_out_id_);
		    case 1:
			    return audio::make_patch_point(trig_out_id_);
		    }
		    nst::unreachable();
	    });
}

float Sequencer::change_control(ControlChange cc) {
	switch (cc.index) {
	case 0:
		return normalized(num_steps_ += cc.delta);
	case 1:
		return threshold_ctrl.change(*this, threshold_, cc.delta);
	case 2:
		return normalized(slide_ms_ += 5 * cc.delta);
	}
	nst::unreachable();
}

void Sequencer::trigger(AudioEdge e) {
	switch (e) {
	case AudioEdge::RISING_EDGE:
		next_step();
		break;
	case AudioEdge::FALLING_EDGE:
		break;
	}
}

void Sequencer::add_step(SequencerStep *s) { steps_.push_back(s); }
void Sequencer::remove_step() { steps_.pop_back(); }
void Sequencer::update_threshold() { trig_in_.set_threshold(threshold_); }

void Sequencer::next_step() {
	if (steps_.is_empty()) {
		return;
	}
	if (cur_step_ < steps_.size()) {
		steps_[cur_step_]->off();
	}
	cur_step_ = (cur_step_ + 1) % steps_.size();
	const auto amplitude = steps_[cur_step_]->amplitude();
	if (amplitude > 0.0f) {
		trig_out_.amplitude(1.0f);
	} else {
		trig_out_.amplitude(0.0f);
	}
	dc_out_.amplitude(amplitude, slide_ms_);
	steps_[cur_step_]->on();
}

void Sequencer::save(File &file) const {
	save_params(file, num_steps_, threshold_, slide_ms_);
	for (auto s : steps_) {
		file.printf("step: %.8f\n", s->amplitude());
	}
}

void Sequencer::load(File &file) {
	load_params(file, num_steps_, threshold_, slide_ms_);
	update_threshold();
}

float SequencerStep::change_control(ControlChange cc) {
	assert(cc.index == 0);
	amplitude_ += 0.01f * cc.delta;
	return amplitude_;
}

nst::teensy::ColorRGB SequencerStep::led_color() const {
	return on_ ? 0xFFFF00 : display_info().color * (amplitude_ + 0.1f);
}

void SequencerStep::on() { on_ = true; }
void SequencerStep::off() { on_ = false; }
float SequencerStep::amplitude() const { return amplitude_; }
void SequencerStep::set_amplitude(float value) { amplitude_ = value; }

} // namespace sndbx
