#include "display_engine.hpp"

#include "Fonts/FreeSansBoldOblique9pt7b.h"
#include "config/pinouts.hpp"
#include "engine/module_bank.hpp"
#include "sandbox_logo_bitmap.hpp"

namespace sndbx {

namespace {
// Helpers to convert between position index and row, col
auto to_row_col(ModulePosition pos) {
	return std::pair{pos.value / limits::grid_cols,
	                 pos.value % limits::grid_cols};
}

template <typename T = ModulePosition::underlying_t>
auto to_index(T row, T col) {
	return row * limits::grid_cols + col;
}

auto input_colors(const Engine &e, ModulePosition pos) {
	std::array<nst::teensy::ColorRGB, limits::max_in_ports> in_colors{};
	for (auto &c : e.connections()) {
		if (c.dst_pos == pos) {
			const auto &m = e.get_module(c.src_pos);
			if (auto d = m.get_if<Displayable>()) {
				in_colors[c.input_idx] = d->led_color();
			}
		}
	}
	return in_colors;
}

auto output_colors(const Engine &e, ModulePosition pos) {
	std::array<nst::teensy::ColorRGB, limits::max_in_ports> out_colors{};
	for (auto &c : e.connections()) {
		if (c.src_pos == pos) {
			const auto &m = e.get_module(c.dst_pos);
			if (auto d = m.get_if<Displayable>()) {
				out_colors[c.output_idx] = d->led_color();
			}
		}
	}
	return out_colors;
}

void init_canvas(GFXcanvas16 &c) { c.setFont(&FreeSansBoldOblique9pt7b); }

} // namespace

DisplayEngine::DisplayEngine(Adafruit_MultiTrellis &t)
    : screen_{pinouts::tft_cs, pinouts::tft_dc}, led_grid_{t} {
	screen_.modify_canvas(init_canvas);
}

void DisplayEngine::render_frame() {
	screen_.render_frame();
	led_grid_.render_frame();
}

auto DisplayEngine::get_path(ModulePosition start, ModulePosition end)
    -> ConnectionPath {
	ConnectionPath path;
	const auto [end_row, end_col] = to_row_col(end);
	auto [row, col] = to_row_col(start);

	while (col != end_col) {
		if (col > end_col) {
			--col;
		}
		if (col < end_col) {
			++col;
		}
		path.push_back(to_index(row, col));
	}
	while (row != end_row) {
		if (row > end_row) {
			--row;
		}
		if (row < end_row) {
			++row;
		}
		path.push_back(to_index(row, col));
	}
	return path;
}

void DisplayEngine::draw_modules() {
	for (std::size_t i{}; i < display_grid_.size(); ++i) {
		if (const auto &e = display_grid_[i]) {
			led_grid_.draw_pixel(i, e->module.led_color() * led_brightness_);
		}
	}
}

void DisplayEngine::draw_led(std::size_t index, nst::teensy::ColorRGB color) {
	led_grid_.draw_pixel(index, color * led_brightness_);
}

void DisplayEngine::led_brightness(float percent) {
	led_brightness_ = std::clamp(percent, 0.0f, 1.0f);
}
void DisplayEngine::draw_connection(ModulePosition src, ModulePosition dst,
                                    nst::teensy::ColorRGB color) {
	constexpr static auto path_color = nst::teensy::ColorRGB{0xFFFFFF} * 0.1f;
	auto draw_path = [this](const auto &path) {
		for (auto idx : path) {
			led_grid_.draw_pixel(idx, path_color * led_brightness_);
		}
	};

	auto count_modules_crossed = [this](const auto &path) {
		int crossings{};
		for (auto idx : path) {
			if (display_grid_[idx]) {
				++crossings;
			}
		}
		return crossings;
	};

	// prefer the path that crosses the least number of other modules
	const auto path1 = get_path(src, dst);
	const auto path1_crossings = count_modules_crossed(path1);

	if (path1_crossings == 1) {
		draw_path(path1);
		return;
	}

	const auto path2 = get_path(dst, src);
	const auto path2_crossings = count_modules_crossed(path2);

	path2_crossings < path1_crossings ? draw_path(path2) : draw_path(path1);
}

void DisplayEngine::add_module(const Displayable &module, ModulePosition pos) {
	display_grid_[pos.value].emplace(module);
}

void DisplayEngine::reset(ModulePosition pos) {
	display_grid_[pos.value].reset();
}

void DisplayEngine::display_module(const Engine &engine, ModulePosition pos) {
	const auto &entry = display_grid_[pos.value];
	if (!entry) {
		return;
	}

	const auto &module = entry->module;

	const auto in_colors = input_colors(engine, pos);
	const auto out_colors = output_colors(engine, pos);

	screen_.clear();
	draw_screen<ui::ModuleDisplay>(module, entry->ctrl_vals, in_colors,
	                               out_colors);
}

void DisplayEngine::display_patch(const Engine &e, ModulePosition src,
                                  std::uint8_t out, ModulePosition dst,
                                  std::uint8_t in) {
	const auto in_colors = input_colors(e, dst);
	const auto out_colors = output_colors(e, src);
	clear_screen();
	draw_screen<ui::PatchDisplayPage>(
	    ui::PatchDisplayPage::Fields{.src = display_grid_[src.value]->module,
	                                 .dst = display_grid_[dst.value]->module,
	                                 .out_colors = out_colors,
	                                 .in_colors = in_colors,
	                                 .out_port = out,
	                                 .in_port = in,
	                                 .is_patched = true});
}
void DisplayEngine::display_unpatch(const Engine &e, ModulePosition src,
                                    std::uint8_t out, ModulePosition dst,
                                    std::uint8_t in) {
	const auto in_colors = input_colors(e, dst);
	const auto out_colors = output_colors(e, src);
	clear_screen();
	draw_screen<ui::PatchDisplayPage>(
	    ui::PatchDisplayPage::Fields{.src = display_grid_[src.value]->module,
	                                 .dst = display_grid_[dst.value]->module,
	                                 .out_colors = out_colors,
	                                 .in_colors = in_colors,
	                                 .out_port = out,
	                                 .in_port = in,
	                                 .is_patched = false});
}

void DisplayEngine::update_module_ctrl(ModulePosition pos, std::size_t idx,
                                       float normalized_val) {
	// scale from float 0.0 - 1.0 to 0 - 255
	const auto val = normalized_val * std::numeric_limits<std::uint8_t>::max();
	display_grid_[pos.value]->ctrl_vals[idx] = val;
}

void DisplayEngine::draw_led_keyboard() {
	using namespace nst::teensy;
	constexpr static auto key_color = ColorRGB{0x000606};
	constexpr static auto lighter_key_color = ColorRGB{0x008888};
	constexpr static auto number_key_color = ColorRGB{0x080808};
	constexpr static auto backspc_key_color = ColorRGB{0x060626};
	constexpr static auto enter_key_color = ColorRGB{0x008F00};
	constexpr static auto esc_key_color = ColorRGB{0x8F0000};

	constexpr static auto num_keys = 40U;
	for (std::size_t key{}; key < num_keys; ++key) {
		const auto color = [key]() {
			if (key >= 26 && key < 37) {
				return number_key_color;
			}
			switch (key) {
			case 37:
				return backspc_key_color;
			case 38:
				return enter_key_color;
			case 39:
				return esc_key_color;
			}
			return (key % 2 == 0) ? lighter_key_color : key_color;
		}();

		draw_led(limits::grid_cols * 2 + key, color);
	}
}

void DisplayEngine::draw_module_bank(std::size_t window_start) {
	for (std::size_t i{}; i < limits::grid_cols; ++i) {
		if (i >= module_bank.size()) {
			return;
		}
		const auto bank_idx = (window_start + i) % module_bank.size();
		draw_led(config::bank_start_idx + i, module_bank[bank_idx].color);
	}
}

void DisplayEngine::clear_module_bank() {
	for (std::size_t i{config::bank_start_idx}; i < limits::grid_size; ++i) {
		draw_led(i, 0);
	}
}

void DisplayEngine::draw_splash_screen() {
	draw_screen<ui::Bitmap>(logo_bitmap, limits::screen_width_px,
	                        limits::screen_height_px, 0, 0);
}
} // namespace sndbx
