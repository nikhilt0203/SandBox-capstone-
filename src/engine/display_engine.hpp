#ifndef SANDBOX_DISPLAY_ENGINE_HPP_
#define SANDBOX_DISPLAY_ENGINE_HPP_

#include <array>
#include <optional>

#include <nst/teensy/ILI9341_display.hpp>
#include <nst/teensy/trellis_led_display.hpp>

#include "displayable.hpp"
#include "engine.hpp"
#include "module_position.hpp"
#include "ui/screen_elements.hpp"

namespace sndbx {
using Screen = nst::teensy::TFT;

using LEDGrid =
    nst::teensy::TrellisLEDDisplay<Adafruit_MultiTrellis, limits::grid_rows,
                                   limits::grid_cols>;

namespace ui {

template <typename Display> void clear(Display &d) { d.clear(); }

inline void print(Screen &s, ColoredText text, std::uint32_t size = 4,
                  std::uint32_t x = 0, std::uint32_t y = 0) {
	auto &frame = s.current_frame();
	frame.setTextColor(to_565_hex(text.color));
	frame.setTextSize(size);
	frame.setCursor(x, y);
	frame.print(text.text);
}

} // namespace ui

class DisplayEngine {
  public:
	explicit DisplayEngine(Adafruit_MultiTrellis &t);

	void render_frame();

	void draw_connection(ModulePosition src, ModulePosition dst,
	                     nst::teensy::ColorRGB color);

	void display_module(const Engine &e, ModulePosition pos);
	void display_patch(const Engine &e, ModulePosition src, std::uint8_t out,
	                   ModulePosition dst, std::uint8_t in);
	void display_unpatch(const Engine &e, ModulePosition src, std::uint8_t out,
	                     ModulePosition dst, std::uint8_t in);

	void add_module(const Displayable &module, ModulePosition pos);

	void reset(ModulePosition pos);

	void update_module_ctrl(ModulePosition pos, std::size_t idx,
	                        float normalized_val);

	void draw_modules();
	void draw_led(std::size_t index, nst::teensy::ColorRGB color);

	[[nodiscard]] const auto &led_grid() const { return led_grid_; }
	[[nodiscard]] const auto &screen() const { return screen_; }
	[[nodiscard]] auto &led_grid() { return led_grid_; }
	[[nodiscard]] auto &screen() { return screen_; }

	void clear_screen() { screen_.clear(); }
	void clear_led_grid() { led_grid_.clear(); }

	template <typename Element, typename... Args>
	void draw_led_grid(Args &&...args) {
		Element(std::forward<Args>(args)..., led_grid_.current_frame()).draw();
	}

	template <typename Element, typename... Args>
	void draw_screen(Args &&...args) {
		Element(std::forward<Args>(args)..., screen_.current_frame()).draw();
	}

	void draw_splash_screen();
	void draw_led_keyboard();

	void draw_module_bank(std::size_t window_start);
	void clear_module_bank();

    void led_brightness(float percent);

  private:
	using ConnectionPath =
	    nst::inplace_vector<std::uint8_t,
	                        limits::grid_rows + limits::grid_cols>;

	auto get_path(ModulePosition start, ModulePosition end) -> ConnectionPath;

	struct DisplayEntry {
		std::array<std::uint8_t, limits::max_module_ctrls> ctrl_vals{};
		const Displayable &module;

		DisplayEntry(const Displayable &m) : module{m} {}
	};

	std::array<std::optional<DisplayEntry>, limits::grid_size> display_grid_{};
	Screen screen_;
	LEDGrid led_grid_;
	float led_brightness_{0.5f};
};

} // namespace sndbx
#endif