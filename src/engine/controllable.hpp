#ifndef SANDBOX_CONTROLLABLE_HPP_
#define SANDBOX_CONTROLLABLE_HPP_

#include "control_change.hpp"
#include "module_parameter.hpp"
#include <cstdint>

namespace sndbx {

class Controllable {
  public:
	explicit Controllable(std::uint8_t num_ctrls) : num_ctrls_{num_ctrls} {}
	virtual ~Controllable() = default;

	// Returns the new value of the control normalized to [0.0, 1.0]
	virtual float change_control(ControlChange cc) = 0;

	[[nodiscard]] std::uint8_t num_controls() const noexcept {
		return num_ctrls_;
	}

  private:
	std::uint8_t num_ctrls_;
};

} // namespace sndbx

#endif