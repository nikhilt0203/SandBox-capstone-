#ifndef SANDBOX_OSCILLOSCOPE_HPP_
#define SANDBOX_OSCILLOSCOPE_HPP_

#include "audio/audio_buffer.hpp"
#include "engine/module_lib.hpp"
#include "ui/screen_elements.hpp"

namespace sndbx {

class Oscilloscope;

template <>
inline constexpr auto module_info<Oscilloscope> = ModuleDisplayInfo{
    "scope", "displays the input signal", {}, {"in"}, {"out"}, 0x00FFFF};

class Oscilloscope : public Patchable, public Displayable, public Animatable {
  public:
	Oscilloscope() : Patchable{1, 1}, Displayable{module_info<Oscilloscope>} {}

	bool link(AudioGraph &graph) override {
		return audio::register_devices(graph, {&buffer_, buffer_id_});
	}

	AudioPoint patch_point(ModulePort port) const override {
		assert(port.index == 0);
		return audio::make_patch_point(buffer_id_);
	}

	void unlink(AudioGraph &graph) override { graph.remove(buffer_id_); }

	void draw(GFXcanvas16 &frame) const override {
		if (buffer_.is_full()) {
			ui::OscilloscopeFrame{buffer_.flush(), frame}.draw();
		}
	}

  private:
	mutable AudioBuffer<1024> buffer_;
	nst::teensy::AudioID buffer_id_;
};

} // namespace sndbx
#endif