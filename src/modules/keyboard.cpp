#include "keyboard.hpp"

namespace sndbx {

namespace {
constexpr float semitone = 0.01f;

enum class Scale { MAJOR, MINOR, MAJOR_PENT, MINOR_PENT, CHROMATIC };

using Intervals = std::array<std::uint8_t, 7>;

struct ScaleIntervalPattern {
	Scale scale;
	std::uint8_t length;
	Intervals intervals;
};

constexpr std::array<ScaleIntervalPattern, 5> scales{
    ScaleIntervalPattern{Scale::MAJOR, 7, Intervals{2, 2, 1, 2, 2, 2, 1}},
    ScaleIntervalPattern{Scale::MINOR, 7, Intervals{2, 1, 2, 2, 1, 2, 2}},
    ScaleIntervalPattern{Scale::MAJOR_PENT, 5, Intervals{2, 2, 3, 2, 3, 0, 0}},
    ScaleIntervalPattern{Scale::MINOR_PENT, 5, Intervals{3, 2, 2, 3, 2, 0, 0}},
    ScaleIntervalPattern{Scale::CHROMATIC, 1, Intervals{1}}};
} // namespace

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
		switch (out) {
		case 0:
			return audio::make_patch_point(dc_out_id_);
		case 1:
			return audio::make_patch_point(trig_out_id_);
		}
		nst::unreachable();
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
	nst::unreachable();
}
    
void Keyboard::add_key(KeyboardKey *k) {
	const auto last_amplitude =
	    keys_.is_empty() ? 0.0f : keys_.back()->amplitude();
	const auto note_index =
	    keys_.is_empty() ? 0 : (keys_.size() - 1) % scales[scale_].length;
	const auto new_amplitude =
	    last_amplitude + (0.01f * scales[scale_].intervals[note_index]);
	Serial.println(new_amplitude);
	k->set_amplitude(new_amplitude);
	keys_.push_back(k);
}
void Keyboard::remove_key() { keys_.pop_back(); }

void Keyboard::on_key_press(float amplitude) {
	dc_out_.amplitude(amplitude, slide_ms_);
	trig_out_.amplitude(1.0f);
	++num_keys_pressed_;
}

void Keyboard::on_key_release() {
	if (num_keys_pressed_ == 0) {
		return;
	}
	--num_keys_pressed_;
	if (num_keys_pressed_ == 0) {
		trig_out_.amplitude(0.0f);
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

KeyboardKey::KeyboardKey()
    : Controllable{1}, Displayable{module_info<KeyboardKey>} {
	update_led_color();
}

void KeyboardKey::set_parent(Keyboard *parent) {
	parent_ = parent;
	parent_->add_key(this);
}

float KeyboardKey::change_control(ControlChange cc) {
	assert(cc.index == 0);
	amplitude_ += 0.01f * cc.delta;
	update_led_color();
	return amplitude_;
}

nst::teensy::ColorRGB KeyboardKey::led_color() const { return led_color_; }

void KeyboardKey::update_led_color() {
	led_color_ = display_info().color * (amplitude_ + 0.1f);
}
void KeyboardKey::on_press() {
	if (pressed_) {
		return;
	}
	pressed_ = true;
	if (parent_) {
		parent_->on_key_press(amplitude_);
	}
	led_color_ = pressed_color;
}

void KeyboardKey::on_release() {
	if (!pressed_) {
		return;
	}
	pressed_ = false;

	if (parent_) {
		parent_->on_key_release();
	}
	update_led_color();
}

float KeyboardKey::amplitude() const { return amplitude_; }
void KeyboardKey::set_amplitude(float value) {
	amplitude_ = value;
	update_led_color();
}

} // namespace sndbx
