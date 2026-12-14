#include "oscillator.hpp"

#include <nst/teensy/audio_guard.hpp>

namespace {
struct Waveform {
	constexpr Waveform(const char *name, short id, nst::teensy::ColorRGB color)
	    : id{id}, name{name}, color{color} {}

	short id;
	const char *name;
	nst::teensy::ColorRGB color;
};

inline constexpr std::array<Waveform, 7> waveforms = {
    Waveform{"sine", WAVEFORM_SINE, 0x00FF00},
    Waveform{"square", WAVEFORM_SQUARE, 0xFF0000},
    Waveform{"saw", WAVEFORM_SAWTOOTH, 0xFF00FF},
    Waveform{"triangle", WAVEFORM_TRIANGLE, 0xFFF000},
    Waveform{"pulse", WAVEFORM_PULSE, 0x000832},
    Waveform{"rev saw", WAVEFORM_SAWTOOTH_REVERSE, 0x0B817E},
    Waveform{"s&h noise", WAVEFORM_SAMPLE_HOLD, 0x709F77}};

} // namespace

namespace sndbx {

bool Oscillator::link(AudioGraph &graph) {
	return audio::register_devices(
	    graph, {{&synth_, synth_id_}, {&waveform_trig_, waveform_trig_id_}});
}

void Oscillator::unlink(AudioGraph &graph) {
	graph.remove(synth_id_);
	graph.remove(waveform_trig_id_);
}

AudioPoint Oscillator::patch_point(ModulePort port) const {
	auto in_map = [this](auto in) {
		switch (in) {
		case 0:
			return audio::make_patch_point(synth_id_);
		case 1:
			return audio::make_patch_point(waveform_trig_id_);
		}
		nst::unreachable();
	};
	auto out_map = [this](auto out) {
		assert(out == 0);
		return audio::make_patch_point(synth_id_);
	};
	return audio::map_module_port(port, in_map, out_map);
}

float Oscillator::change_control(ControlChange cc) {
	switch (cc.index) {
	case 0:
		// add more visual resolution to the low end
		return powf(coarse_ctrl.change(*this, frequency_, cc.delta), 0.3f);
	case 1:
		return fine_ctrl.change(*this, fine_tune_offset_, cc.delta);
	case 2:
		return fm_ctrl.change(*this, fm_depth_, cc.delta);
	case 3:
		return waveform_ctrl.change(*this, waveform_idx_, cc.delta);
	}
	nst::unreachable();
}

ColoredText Oscillator::display_text() const {
	const auto &wave = waveforms[waveform_idx_];
	return {wave.name, wave.color};
}

nst::teensy::ColorRGB Oscillator::led_color() const {
	return waveforms[waveform_idx_].color;
}

void Oscillator::trigger(AudioEdge e) {
	switch (e) {
	case AudioEdge::RISING_EDGE: {
		waveform_ctrl.change(*this, waveform_idx_, 1);
		break;
	}
	case AudioEdge::FALLING_EDGE:
		break;
	}
}

void Oscillator::update_frequency() {
	synth_.frequency(frequency_ + fine_tune_offset_);
}

void Oscillator::update_fm_depth() { synth_.frequencyModulation(fm_depth_); }

void Oscillator::update_waveform() {
	synth_.begin(waveforms[waveform_idx_].id);
}

void Oscillator::init_synth() {
	nst::teensy::AudioGuard guard{};
	synth_.amplitude(0.5);
	update_waveform();
	update_frequency();
	update_fm_depth();
}

void Oscillator::save(File &file) const {
	save_params(file, frequency_, fine_tune_offset_, fm_depth_, waveform_idx_);
}

void Oscillator::load(File &file) {
	load_params(file, frequency_, fine_tune_offset_, fm_depth_, waveform_idx_);
	update_frequency();
	update_fm_depth();
	update_waveform();
}

} // namespace sndbx