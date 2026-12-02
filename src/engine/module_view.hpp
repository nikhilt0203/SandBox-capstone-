#ifndef SANDBOX_MODULE_VIEW_HPP_
#define SANDBOX_MODULE_VIEW_HPP_

#include "module_interfaces.hpp"
#include "nst/poly_view.hpp"

namespace sndbx {

namespace detail {
template <class InterfaceList> struct ModuleView {};

template <class... Interfaces>
struct ModuleView<nst::type_list<Interfaces...>> {
	using type = nst::poly_view<Interfaces...>;
};
} // namespace detail

using ModuleView = detail::ModuleView<ModuleInterfaces>::type;

} // namespace sndbx

#endif