#include "keyboard.hpp"

namespace sndbx {

bool Keyboard::link(AudioGraph &graph) {
	return audio::register_devices(
	    graph, {{&dc_out_, dc_out_id_}, {&trig_out_, trig_out_id_}});
}

void Keyboard::unlink(AudioGraph &graph) {
	graph.remove(dc_out_id_);
	graph.remove(trig_out_id_);
}

AudioPoint Keyboard::patch_point(ModulePort port) const {
	return audio::map_module_port(port, audio::no_inputs, [this](auto out) {
		assert(out == 0);
		return audio::make_patch_point(dc_out_id_);
	});
}

float Keyboard::change_control(ControlChange cc) {
	switch (cc.index) {
	case 0:
		return normalized(num_keys_ += cc.delta);
	case 1:
		return normalized(scale_ += cc.delta);
	case 2:
		return normalized(slide_ms_ += 5 * cc.delta);
	}
}

const ModuleDisplayInfo &Keyboard::display_info() const {
	return module_info<Keyboard>;
}

void Keyboard::add_key(KeyboardKey *k) { keys_.push_back(k); }
void Keyboard::remove_key() { keys_.pop_back(); }

void Keyboard::on_key_press(float amplitude) {
	dc_out_.amplitude(amplitude, slide_ms_);
	trig_out_.on();
	++num_keys_pressed_;
}

void Keyboard::on_key_release() {
	if (--num_keys_pressed_ == 0) {
		trig_out_.off();
	}
}

void Keyboard::save(File &file) const {
	save_params(file, num_keys_, scale_, slide_ms_);
	for (auto key : keys_) {
		file.printf("key: %.8f\n", key->amplitude());
	}
}

void Keyboard::load(File &file) {
	load_params(file, num_keys_, scale_, slide_ms_);
}

// Keyboard key

void KeyboardKey::set_parent(Keyboard *parent) {
	parent_ = parent;
	parent_->add_key(this);
}

float KeyboardKey::change_control(ControlChange cc) {
	assert(cc.index == 0);
	amplitude_ += 0.01f * cc.delta;
	return amplitude_;
}

const ModuleDisplayInfo &KeyboardKey::display_info() const {
	return module_info<KeyboardKey>;
}

nst::teensy::ColorRGB KeyboardKey::led_color() const {
	return display_info().color * (amplitude_ + 0.1f);
}

void KeyboardKey::on_press() {
	if (parent_) {
		parent_->on_key_press(amplitude_);
	}
}

void KeyboardKey::on_release() {
	if (parent_) {
		parent_->on_key_release();
	}
}

float KeyboardKey::amplitude() const { return amplitude_; }
void KeyboardKey::set_amplitude(float value) { amplitude_ = value; }

} // namespace sndbx
