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

// Non-owning, type-erased view of a module. Contains a pointer to each
// possible module interface. If the module does not implement
// an interface, the corresponding pointer is null
using ModuleView = detail::ModuleView<ModuleInterfaces>::type;

} // namespace sndbx

#endif