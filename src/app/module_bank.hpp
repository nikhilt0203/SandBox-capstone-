#ifndef SANDBOX_MODULE_BANK_HPP_
#define SANDBOX_MODULE_BANK_HPP_

#include "engine/module_types.hpp"
#include <array>

namespace sndbx {

struct ModuleBankEntry {
	ModuleType type;
	const char *name;
	const char *description;
	nst::teensy::ColorRGB color;
};

namespace detail {

template <std::size_t... Is>
inline constexpr auto make_module_bank(std::index_sequence<Is...>) {
	return std::array<ModuleBankEntry, ModuleBankTypes::size>{[]() {
		using Module = ModuleTypes::get<Is>;
		return ModuleBankEntry{module_type<Module>, module_info<Module>.name,
		                       module_info<Module>.description,
		                       module_info<Module>.color};
	}()...};
}

} // namespace detail

inline constexpr auto module_bank =
    detail::make_module_bank(ModuleBankTypes::index_sequence{});

template <class Module,
          typename = std::enable_if_t<ModuleBankTypes::contains_v<Module> &&
                                      ModuleTypes::contains_v<Module>>>
inline constexpr std::size_t module_bank_index =
    ModuleBankTypes::index_of<Module>;

} // namespace sndbx

#endif