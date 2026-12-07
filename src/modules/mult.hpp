#ifndef SANDBOX_MULT_HPP_
#define SANDBOX_MULT_HPP_

#include "audio/audio_pass_through.hpp"
#include "engine/module_lib.hpp"

namespace sndbx {
class Mult;

template <>
inline constexpr auto module_info<Mult> =
    ModuleDisplayInfo{"mult",
                      "copies the input signal.",
                      {},
                      {"in"},
                      {"1", "2", "3", "4", "5", "6", "7", "8"},
                      0x5500FF};

class Mult : public Patchable, public Displayable {
  public:
	Mult() : Patchable{1, 8} {}

	bool link(AudioGraph &graph) override {
		return audio::register_devices(graph, {&device_, device_id_});
	}

	void unlink(AudioGraph &graph) override { graph.remove(device_id_); }

	AudioPoint patch_point(ModulePort port) const override {
		return audio::make_patch_point(device_id_);
	}

	const ModuleDisplayInfo &display_info() const override {
		return module_info<Mult>;
	}

  private:
	AudioPassThrough device_;
	nst::teensy::AudioID device_id_;
};

} // namespace sndbx

#endif