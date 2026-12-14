#include "envelope.hpp"

namespace sndbx {

bool Envelope::link(AudioGraph &graph) {
	return audio::register_devices(graph,
	                               {{&env_, env_id_}, {&trig_, trig_id_}});
}

void Envelope::unlink(AudioGraph &graph) {
	graph.remove(env_id_);
	graph.remove(trig_id_);
}

AudioPoint Envelope::patch_point(ModulePort port) const {
	auto in_map = [this](auto in) {
		switch (in) {
		case 0:
			return audio::make_patch_point(env_id_);
		case 1:
			return audio::make_patch_point(trig_id_);
		}
		nst::unreachable();
	};

	auto out_map = [this](auto out) {
		return audio::make_patch_point(env_id_);
	};

	return audio::map_module_port(port, in_map, out_map);
}

float Envelope::change_control(ControlChange cc) {
	switch (cc.index) {
	case 0:
		return attack_ctrl.change(*this, attack_ms_, cc.delta);
	case 1:
		return decay_ctrl.change(*this, decay_ms_, cc.delta);
	case 2:
		return sustain_ctrl.change(*this, sustain_, cc.delta);
	case 3:
		return release_ctrl.change(*this, release_ms_, cc.delta);
	}
	nst::unreachable();
}

nst::teensy::ColorRGB Envelope::led_color() const { return led_color_; }

void Envelope::save(File &file) const {
	save_params(file, attack_ms_, decay_ms_, sustain_, release_ms_);
}
void Envelope::load(File &file) {
	load_params(file, attack_ms_, decay_ms_, sustain_, release_ms_);
	update_attack();
	update_decay();
	update_release();
	update_sustain();
}

void Envelope::trigger(AudioEdge e) {
	switch (e) {
	case AudioEdge::RISING_EDGE:
		env_.noteOn();
		led_color_ = pressed_color;
		break;
	case AudioEdge::FALLING_EDGE:
		env_.noteOff();
		led_color_ = default_color;
		break;
	}
}

void Envelope::on_press() { trigger(AudioEdge::RISING_EDGE); }
void Envelope::on_release() { trigger(AudioEdge::FALLING_EDGE); }

void Envelope::update_attack() { env_.attack(attack_ms_); }
void Envelope::update_decay() { env_.decay(decay_ms_); }
void Envelope::update_sustain() { env_.sustain(sustain_); }
void Envelope::update_release() { env_.release(release_ms_); }

} // namespace sndbx