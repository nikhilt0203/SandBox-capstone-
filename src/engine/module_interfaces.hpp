#ifndef SANDBOX_MODULE_INTERFACES_HPP_
#define SANDBOX_MODULE_INTERFACES_HPP_

#include <nst/type_list.hpp>

#include "animatable.hpp"
#include "controllable.hpp"
#include "displayable.hpp"
#include "engine/patchable.hpp"
#include "engine/pressable.hpp"
#include "io/serializable.hpp"

namespace sndbx {
// All the interfaces that a module may implement
using ModuleInterfaces = nst::type_list<Patchable, Controllable, Pressable,
                                        Displayable, Serializable, Animatable>;
} // namespace sndbx

#endif