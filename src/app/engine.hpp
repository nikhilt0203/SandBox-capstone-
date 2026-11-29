#ifndef SANDBOX_ENGINE_HPP_
#define SANDBOX_ENGINE_HPP_

#include <nst/expected.hpp>
#include <nst/poly_view.hpp>

#include "audio.hpp"
#include "config/config.hpp"
#include "modules/factory/module_map.hpp"
#include "modules/factory/module_pools.hpp"
#include "modules/module_interfaces.hpp"

namespace sndbx {

namespace detail {
template <class InterfaceList> struct ModuleView {};

template <class... Interfaces>
struct ModuleView<nst::type_list<Interfaces...>> {
	using type = nst::poly_view<Interfaces...>;
};
} // namespace detail

using ModuleView = detail::ModuleView<ModuleInterfaces>::type;

struct ModuleConnection {
	ModulePosition src_pos;
	std::uint8_t output_idx;
	ModulePosition dst_pos;
	std::uint8_t input_idx;
};

enum class Error {
	CAPACITY_REACHED,
	MODULE_POOL_EXHAUSTED,
	LOCATION_OCCUPIED,
	MODULE_AUDIO_FAILED,
	NONE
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

	bool save_patch(std::string_view name);

	const auto &connections() const { return connections_; }

	const auto &get_module(ModulePosition pos) const {
		return module_map_[pos];
	}

	auto &get_module(ModulePosition pos) { return module_map_[pos]; }

  private:
	AudioGraph audio_graph_;
	ModuleMap<ModuleView, limits::max_modules> module_map_{};

	nst::inplace_vector<ModuleConnection, limits::max_module_connections>
	    connections_;

	// SerializationBuffer preset_buffer_;

	template <class Module, typename... Args>
	bool create_module(ModulePosition pos, Args &&...args) {
		if (auto module_ptr =
		        module_pools::acquire<Module>(std::forward<Args>(args)...)) {
			module_map_.insert(module_ptr, pos);
			return true;
		}
		return false;
	}

	template <std::size_t... Is>
	bool create_module_impl(ModuleType type, ModulePosition pos,
	                        std::index_sequence<Is...>) {
		// short circuits on success
		return ((ModuleType{Is} == type &&
		         create_module<ModuleTypes::get<Is>>(pos)) ||
		        ...);
	}
};

} // namespace sndbx

#endif