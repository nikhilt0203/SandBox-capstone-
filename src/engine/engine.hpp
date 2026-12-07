#ifndef SANDBOX_ENGINE_HPP_
#define SANDBOX_ENGINE_HPP_

#include <nst/expected.hpp>
#include <nst/poly_view.hpp>

#include "audio.hpp"
#include "config/config.hpp"
#include "module_interfaces.hpp"
#include "module_map.hpp"
#include "module_pools.hpp"
#include "module_types.hpp"
#include "module_view.hpp"

namespace sndbx {

enum class Error {
	CAPACITY_REACHED,
	MODULE_POOL_EXHAUSTED,
	LOCATION_OCCUPIED,
	MODULE_AUDIO_FAILED,
	NONE
};

struct ModuleConnection {
	ModulePosition src_pos;
	std::uint8_t output_idx;
	ModulePosition dst_pos;
	std::uint8_t input_idx;
};

// sequencer bookkeeping
struct SequencerStepData {
	SequencerStep *step;
	ModulePosition pos;
};

struct SequencerData {
	SequencerData(Sequencer *seq, ModulePosition pos)
	    : sequencer{seq}, parent_pos{pos} {}
	Sequencer *sequencer;
	ModulePosition parent_pos;
	nst::inplace_vector<SequencerStepData, Sequencer::max_steps> steps;
};

class Engine {
  public:
	auto create_module(ModuleType type, ModulePosition pos)
	    -> nst::expected<ModuleView, Error>;

	void delete_module(ModulePosition pos);

	bool connect(ModulePosition src_pos, std::uint8_t output_idx,
	             ModulePosition dst_pos, std::uint8_t input_idx);

	bool disconnect(ModulePosition src_pos, std::uint8_t output_idx,
	                ModulePosition dst_pos, std::uint8_t input_idx);

	bool connect_first(ModulePosition src_pos, ModulePosition dst_pos);

	bool disconnect_first(ModulePosition src_pos, ModulePosition dst_pos);

	bool has_module(ModulePosition pos);

	bool connection_exists(ModulePosition src_pos,
	                       ModulePosition dst_pos) const;

	bool connection_exists(ModulePosition src_pos, std::uint8_t output_idx,
	                       ModulePosition dst_pos,
	                       std::uint8_t input_idx) const;

	const auto &connections() const { return connections_; }

	const auto &get_module(ModulePosition pos) const {
		return module_map_[pos];
	}

	auto &get_module(ModulePosition pos) { return module_map_[pos]; }

	bool is_input_open(ModulePosition pos, std::uint8_t input_idx);
	bool is_output_open(ModulePosition pos, std::uint8_t output_idx);

	ModuleType get_module_type(ModulePosition pos);

	// create or delete sequencer steps for the sequencer at 'parent_pos'
	auto add_sequencer_step(ModulePosition parent_pos)
	    -> std::optional<ModulePosition>;
	auto remove_sequencer_step(ModulePosition parent_pos)
	    -> std::optional<ModulePosition>;

	const SequencerData &sequencer_data(ModulePosition parent_pos) const;

  private:
	AudioGraph audio_graph_;
	ModuleMap<ModuleView, limits::max_modules> module_map_{};
	nst::inplace_vector<ModuleConnection, limits::max_module_connections>
	    connections_;

	nst::inplace_vector<SequencerData, limits::max_instances<Sequencer>>
	    sequencer_data_;

	SequencerData *get_sequencer(ModulePosition parent_pos);

	// acquire module from pool and add it to the module map
	template <class Module, typename... Args>
	Module *create_module(ModulePosition pos, Args &&...args) {
		assert(!module_map_.is_occupied(pos));
		if (auto module_ptr =
		        module_pools::acquire<Module>(std::forward<Args>(args)...)) {
			module_map_.insert(module_ptr, pos);
			return module_ptr;
		}
		return nullptr;
	}

	template <std::size_t... Is>
	bool create_module_impl(ModuleType type, ModulePosition pos,
	                        std::index_sequence<Is...>) {
		return ((ModuleType{Is} == type &&
		         create_module<ModuleTypes::get<Is>>(pos)) ||
		        ...);
	}
};

} // namespace sndbx

#endif