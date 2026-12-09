#include "display_engine.hpp"

#include "Fonts/FreeSansBoldOblique9pt7b.h"
#include "config/pinouts.hpp"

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

using PortColors = std::array<nst::teensy::ColorRGB, limits::max_in_ports>;

auto connected_module_colors(const Engine &e, ModulePosition pos) {
	PortColors input_colors;
	PortColors output_colors;

	for (auto &c : e.connections()) {
		if (c.dst_pos == pos) {
			const auto &m = e.get_module(c.src_pos);
			if (auto d = m.get_if<Displayable>()) {
				input_colors[c.input_idx] = d->led_color();
			}
		} else if (c.src_pos == pos) {
			const auto &m = e.get_module(c.dst_pos);
			if (auto d = m.get_if<Displayable>()) {
				output_colors[c.output_idx] = d->led_color();
			}
		}
	}
	return std::pair{input_colors, output_colors};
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

void DisplayEngine::draw_connection(ModulePosition src, ModulePosition dst,
                                    nst::teensy::ColorRGB color) {
	auto draw_path = [this, color](const auto &path) {
		for (auto idx : path) {
			led_grid_.draw_pixel(idx, color * led_brightness_);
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
	const auto &info = module.display_info();

	const auto [input_colors, output_colors] =
	    connected_module_colors(engine, pos);

	const auto module_page = ui::ModuleDisplay{
	    module.display_text(), info.ctrl_names,        info.in_names,
	    info.out_names,        entry->ctrl_vals,       input_colors,
	    output_colors,         screen_.current_frame()};

	screen_.clear();
	module_page.draw();
}

void DisplayEngine::update_module_ctrl(ModulePosition pos, std::size_t idx,
                                       float normalized_val) {
	// scale from float 0.0 - 1.0 to 0 - 255
	const auto val = normalized_val * std::numeric_limits<std::uint8_t>::max();
	display_grid_[pos.value]->ctrl_vals[idx] = val;
}

} // namespace sndbx
