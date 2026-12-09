#ifndef SANDBOX_MODULE_POOLS_HPP_
#define SANDBOX_MODULE_POOLS_HPP_

#include "module_types.hpp"
#include <cstddef>

namespace sndbx {
namespace detail {

// accesses a per-module pool. sized by the max_instances variable template
// in module_types.hpp
template <class Module> auto &module_pool() {
	static nst::object_pool<Module, limits::max_instances<Module>> pool;
	return pool;
}

template <class Module> static void release(void *module) {
	module_pool<Module>().release(static_cast<Module *>(module));
}

using ReleaseTable = std::array<void (*)(void *), ModuleTypes::size>;

template <std::size_t... Is>
inline constexpr auto make_release_table(std::index_sequence<Is...>) {
	return ReleaseTable{&release<ModuleTypes::get<Is>>...};
}

// function pointer table to release a module from the correct pool.
// created from the ModuleTypes type list
inline constexpr auto release_table =
    make_release_table(ModuleTypes::index_sequence{});

} // namespace detail

namespace module_pools {

// constructs a module in its pool inplace
template <class Module, typename... Args>
[[nodiscard]] inline auto acquire(Args &&...args) {
	return detail::module_pool<Module>().acquire(std::forward<Args>(args)...);
}

// destructs a particular module in its pool
inline void release(ModuleType type, void *module) {
	detail::release_table[type.value](module);
}

} // namespace module_pools

} // namespace sndbx

#endif