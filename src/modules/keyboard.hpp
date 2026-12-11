#ifndef SANDBOX_KEYBOARD_HPP_
#define SANDBOX_KEYBOARD_HPP_

#include "audio/audio_trigger_out.hpp"
#include "engine/module_lib.hpp"

namespace sndbx {
class Keyboard;
class KeyboardKey;

enum class Scale { MAJOR, MINOR, MAJOR_PENT, MINOR_PENT, CHROMATIC };

template <>
inline constexpr auto module_info<Keyboard> = ModuleDisplayInfo{
    "keyboard", "cv source", {"keys", "scale"}, {}, {"out"}, 0x00FA67};

class Keyboard : public Patchable,
                 public Controllable,
                 public Displayable,
                 public Serializable {
  public:
	Keyboard()
	    : Patchable{0, 1}, Controllable{2}, Displayable{module_info<Keyboard>} {
	}

	bool link(AudioGraph &graph) override;
	void unlink(AudioGraph &graph) override;
	AudioPoint patch_point(ModulePort port) const override;

	float change_control(ControlChange cc) override;

	void save(File &file) const override;
	void load(File &file) override;

	void add_key(KeyboardKey *key);
	void remove_key();
	void on_key_press(float key_amplitude);
	void on_key_release();

	constexpr static auto max_keys = 32U;

  private:
	std::size_t num_keys_pressed_{};
	nst::inplace_vector<KeyboardKey *, max_keys> keys_;

	AudioSynthWaveformDc dc_out_;
	nst::teensy::AudioID dc_out_id_;
	AudioTriggerOutput trig_out_;
	nst::teensy::AudioID trig_out_id_;

	ModuleParameter<int, WrapAtBounds> scale_{0, 4, 0};
	ModuleParameter<std::size_t> num_keys_{0, max_keys, 0};
	ModuleParameter<float> slide_ms_{0.0f, 100.0f, 0.0f};
};

template <>
inline constexpr auto module_info<KeyboardKey> =
    ModuleDisplayInfo{"key", "", {"value"}, {}, {}, 0x00FA67};

class KeyboardKey : public Controllable, public Displayable, public Pressable {
  public:
	KeyboardKey() : Controllable{1}, Displayable{module_info<KeyboardKey>} {}

	void set_parent(Keyboard *parent);

	float change_control(ControlChange cc) override;
	nst::teensy::ColorRGB led_color() const override;

	void on_press();
	void on_release();

	float amplitude() const;
	void set_amplitude(float value);

  private:
	constexpr static auto pressed_color = nst::teensy::blend(
	    module_info<KeyboardKey>.color, nst::teensy::ColorRGB{0xFF0066}, 0.5);

	ModuleParameter<float> amplitude_{0.0f, 1.0f, 0.0f};
	nst::teensy::ColorRGB led_color_{display_info().color};
	Keyboard *parent_{};
};
} // namespace sndbx

#endif