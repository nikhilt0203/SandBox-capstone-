#ifndef SANDBOX_BITCRUSHER_HPP_
#define SANDBOX_BITCRUSHER_HPP_

#include "engine/module_lib.hpp"

namespace sndbx {
class Bitcrusher;

template <>
inline constexpr auto module_info<Bitcrusher> = ModuleDisplayInfo{
    "bitcrusher", "downsampling effect.", {"crush"}, {"in"}, {"out"}, 0xAAFF89};

class Bitcrusher : public Patchable,
                   public Controllable,
                   public Displayable,
                   public Serializable {
  public:
	Bitcrusher()
	    : Patchable{1, 1}, Controllable{1},
	      Displayable{module_info<Bitcrusher>} {}

	bool link(AudioGraph &graph) override {
		return audio::register_devices(graph, {&device_, device_id_});
	}

	void unlink(AudioGraph &graph) override { graph.remove(device_id_); }

	AudioPoint patch_point(ModulePort port) const override {
		assert(port.index == 0);
		return audio::make_patch_point(device_id_);
	}

	float change_control(ControlChange cc) override {
		assert(cc.index == 0);
		return bits_ctrl.change(*this, bits_, cc.delta);
	}

	void save(File &file) const override { save_params(file, bits_); }
	void load(File &file) override {
		load_params(file, bits_);
		update_bits();
	}

  private:
	void update_bits() { device_.bits(bits_); }

	AudioEffectBitcrusher device_;
	nst::teensy::AudioID device_id_;

	ModuleParameter<int> bits_{0, 16, 8};

	constexpr static auto bits_ctrl =
	    ModuleControl{curves::linear<int>, &Bitcrusher::update_bits};
};

} // namespace sndbx

#endif