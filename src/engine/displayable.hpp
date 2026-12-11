#ifndef SANDBOX_DISPLAYABLE_HPP_
#define SANDBOX_DISPLAYABLE_HPP_

#include <nst/teensy/color.hpp>

#include "module_display_info.hpp"
#include "ui/ui_text.hpp"

namespace sndbx {

class Displayable {
  public:
	explicit Displayable(const ModuleDisplayInfo &info) : info_{info} {}
	virtual ~Displayable() = default;

	[[nodiscard]] virtual ColoredText display_text() const {
		return ColoredText{display_info().name, display_info().color};
	}

	[[nodiscard]] virtual nst::teensy::ColorRGB led_color() const {
		return display_info().color;
	}

	[[nodiscard]] const ModuleDisplayInfo &display_info() const {
		return info_;
	}

  private:
	const ModuleDisplayInfo &info_;
};

} // namespace sndbx

#endif