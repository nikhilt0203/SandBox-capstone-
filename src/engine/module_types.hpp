#ifndef SANDBOX_MODULE_TYPES_HPP_
#define SANDBOX_MODULE_TYPES_HPP_

#include <nst/object_pool.hpp>
#include <nst/strong_alias.hpp>
#include <nst/type_list.hpp>

#include "modules/amplifier.hpp"
#include "modules/audio_out.hpp"
#include "modules/bitcrusher.hpp"
#include "modules/combine.hpp"
#include "modules/dc.hpp"
#include "modules/envelope.hpp"
#include "modules/keyboard.hpp"
#include "modules/mixer.hpp"
#include "modules/mult.hpp"
#include "modules/oscillator.hpp"
#include "modules/oscilloscope.hpp"
#include "modules/reverb.hpp"
#include "modules/sequencer.hpp"
#include "modules/vca.hpp"
#include "modules/vcf.hpp"

namespace sndbx {
// All modules recognized by the system. Saved patches identify module types by
// their index in this list.
using ModuleTypes =
    nst::type_list<AudioOut, Oscillator, VCF, Envelope, VCA, Mixer, Mult,
                   Reverb, Sequencer, SequencerStep, Oscilloscope, Keyboard,
                   KeyboardKey, DigitalCombine, DCGenerator, Amplifier,
                   Bitcrusher>;

// Module types that can be created by the user
using ModuleBankTypes =
    nst::type_list<AudioOut, Oscillator, VCF, Envelope, VCA, Mixer, Mult,
                   Reverb, Bitcrusher, DigitalCombine, Sequencer, Keyboard,
                   DCGenerator, Amplifier, Oscilloscope>;

namespace limits {
// Max instances per module, default 16
template <class Module> inline constexpr std::size_t max_instances = 16;

template <> inline constexpr std::size_t max_instances<AudioOut> = 1;
template <> inline constexpr std::size_t max_instances<Oscillator> = 32;
template <> inline constexpr std::size_t max_instances<Envelope> = 32;
template <> inline constexpr std::size_t max_instances<Reverb> = 2;
template <> inline constexpr std::size_t max_instances<Oscilloscope> = 2;
template <> inline constexpr std::size_t max_instances<Sequencer> = 5;
template <> inline constexpr std::size_t max_instances<SequencerStep> = 54;
template <> inline constexpr std::size_t max_instances<Keyboard> = 5;
template <> inline constexpr std::size_t max_instances<KeyboardKey> = 54;
template <> inline constexpr std::size_t max_instances<DCGenerator> = 32;
} // namespace limits

// Unique ID for a module type
struct ModuleType : public nst::strong_alias<std::size_t, ModuleType> {
	using strong_alias::strong_alias;

	constexpr bool operator==(const ModuleType &other) const noexcept {
		return value == other.value;
	}
	constexpr bool operator!=(const ModuleType &other) const noexcept {
		return value != other.value;
	}
};

// Get the ID of a module type
template <class Module,
          typename = std::enable_if_t<ModuleTypes::contains_v<Module>>>
inline constexpr auto module_type = ModuleType{ModuleTypes::index_of<Module>};

} // namespace sndbx

#endif