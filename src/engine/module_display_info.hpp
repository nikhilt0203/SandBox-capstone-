#ifndef SANDBOX_MODULE_DISPLAY_INFO_HPP_
#define SANDBOX_MODULE_DISPLAY_INFO_HPP_

#include <array>
#include <charconv>
#include <string_view>
#include <tuple>

#include <nst/color.hpp>
#include <nst/inplace_string.hpp>

#include "config/config.hpp"

namespace sndbx {

using ModulePortNames = std::array<const char *, limits::max_in_ports>;
using ModuleControlNames = std::array<const char *, limits::max_module_ctrls>;

struct ModuleDisplayInfo {
	ModulePortNames in_names;
	ModulePortNames out_names;
	ModuleControlNames ctrl_names;
	const char *name;
	const char *description;
	nst::teensy::ColorRGB color;

	constexpr ModuleDisplayInfo(const char *name, const char *desc,
	                            ModuleControlNames ctrls, ModulePortNames ins,
	                            ModulePortNames outs,
	                            nst::teensy::ColorRGB color)
	    : in_names{ins}, out_names{outs}, ctrl_names{ctrls}, name{name},
	      description{desc}, color{color} {}
};

inline constexpr ModuleDisplayInfo default_module_info = {
    "unnamed", "no description", {}, {}, {}, 0xFFFFFF};

template <class Module>
inline constexpr ModuleDisplayInfo module_info = default_module_info;

template <class Module>
inline constexpr auto module_color = module_info<Module>.color;

} // namespace sndbx

#endif