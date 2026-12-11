#ifndef SANDBOX_SCREEN_ELEMENTS_HPP_
#define SANDBOX_SCREEN_ELEMENTS_HPP_

#include <string_view>

#include <nst/inplace_vector.hpp>
#include <nst/teensy/ILI9341_display.hpp>

#include "config/config.hpp"
#include "engine/module_display_info.hpp"
#include "ui/ui_element.hpp"
#include "ui/ui_text.hpp"

namespace sndbx {

using ScreenElement =
    UIElement<GFXcanvas16, limits::screen_width_px, limits::screen_height_px>;

namespace ui {
class Text : public ScreenElement {
  public:
	Text(SizedColoredText data, int x, int y, GFXcanvas16 &frame)
	    : ScreenElement{x, y, 0, 0, frame}, text_{data.text},
	      color_565_{to_565_hex(data.color)}, size_{data.size} {
		frame.setTextSize(size_);
		int16_t x_ignore, y_ignore;
		frame.getTextBounds(text_, (int16_t)x_, (int16_t)y_, &x_ignore,
		                    &y_ignore, (uint16_t *)&width_,
		                    (uint16_t *)&height_);
		height_ = max_text_height();
	}

	void draw() const {
		frame_.setTextColor(color_565_);
		frame_.setTextSize(size_);
		frame_.setCursor(x_ - size_, y_ + height_ - size_ * 3);
		frame_.println(text_);
	}

	[[nodiscard]] auto color() const { return color_565_; }

	static void print(SizedColoredText data, std::uint16_t x, std::uint16_t y,
	                  GFXcanvas16 &frame) {
		frame.setTextColor(to_565(data.color).hex());
		frame.setTextSize(data.size);
		frame.setCursor(x, y);
		frame.print(data.text);
	}

  private:
	int max_text_height() const {
		int16_t x, y;
		std::uint16_t width, height;
		// characters with largest height range, make text boxes more consistent
		frame_.getTextBounds("gT", (int16_t)x_, (int16_t)y_, &x, &y, &width,
		                     &height);
		return height;
	}

	const char *text_;
	std::uint16_t color_565_;
	std::size_t size_;
};

class ErrorDisplay : public ScreenElement {
  public:
	ErrorDisplay(const char *msg, GFXcanvas16 &frame)
	    : ScreenElement{frame_width, frame_height, frame},
	      text_{{msg, 0xFFFFFF, 1}, 0, 120, frame} {
		text_.center_x();
	}

	void draw() const {
		Text::print({"error", 0xFF0000, 2}, 115, 80, frame_);
		text_.draw();
	}

  private:
	Text text_;
};

class Bitmap : public ScreenElement {
  public:
	Bitmap(const std::uint16_t *bitmap565, std::uint16_t width,
	       std::uint16_t height, std::uint16_t x, std::uint16_t y,
	       GFXcanvas16 &frame)
	    : ScreenElement{x, y, width, height, frame}, data_{bitmap565} {}

	void draw() const { frame_.drawRGBBitmap(x_, y_, data_, width_, height_); }

  private:
	const std::uint16_t *data_;
};

class Knob : public ScreenElement {
  public:
	constexpr static auto radius = 25;
	constexpr static auto width = radius * 2 + 1;

  public:
	Knob(int x, int y, float percent_turned, std::string_view label,
	     GFXcanvas16 &frame)
	    : ScreenElement{x, y, Knob::width, Knob::width, frame},
	      percent_turned_{percent_turned}, label_{label} {}

	void draw() const {
		// Knob
		frame_.drawCircle(x_, y_, Knob::radius, ILI9341_WHITE);
		frame_.drawCircle(x_, y_, 10, ILI9341_DARKGREY);

		constexpr static auto min_rotation = 120;
		constexpr static auto max_rotation = 420;
		constexpr static auto mark_radius = 6;
		constexpr static auto mark_scale = 0.9f;
		constexpr static auto text_x_offset = 2;
		constexpr static auto text_y_offset = 20;

		const auto degrees_turned = static_cast<int>(
		    min_rotation + (percent_turned_ * (max_rotation - min_rotation)));

		const auto angle = degrees_turned % 360 * (M_PI / 180.0f);
		const auto offset = (Knob::radius - mark_radius) * mark_scale;

		const auto mark_x = static_cast<int>(x_ + std::cos(angle) * offset);
		const auto mark_y = static_cast<int>(y_ + std::sin(angle) * offset);

		frame_.fillCircle(mark_x, mark_y, mark_radius, ILI9341_WHITE);

		// Knob label
		int16_t text_x;
		int16_t text_y;
		std::uint16_t text_width;
		std::uint16_t text_height;
		frame_.setTextSize(1);
		frame_.getTextBounds(label_.data(), 0, y_, &text_x, &text_y,
		                     &text_width, &text_height);

		text_x =
		    (x_ - Knob::radius) + ((width_ - text_width) / 2) - text_x_offset;
		text_y = y_ + Knob::radius + text_y_offset;

		frame_.setCursor(text_x, text_y);
		frame_.setTextColor(ILI9341_LIGHTGREY);
		frame_.print(label_.data());
	}

  public:
	float percent_turned_;
	std::string_view label_;
};

class PortsDisplay : public ScreenElement {
  public:
	PortsDisplay(
	    const ModulePortNames &labels,
	    const std::array<nst::teensy::ColorRGB, limits::max_in_ports> &colors,
	    int x, int y, GFXcanvas16 &frame)
	    : ScreenElement{x, y, 0, square_width, frame}, labels_{labels},
	      colors_{colors} {
		const auto num_ports = labels_.size();
		width_ = (num_ports == 0)
		             ? 0
		             : square_width * num_ports + spacing_px * (num_ports - 1);
	}

	void draw() const {
		for (std::size_t i{}; i < std::min(labels_.size(), colors_.size());
		     ++i) {
			const auto label_text = labels_[i];
			if (!label_text) {
				continue;
			}

			int x = x_ + i * (square_width + spacing_px);
			const auto color_565 =
			    static_cast<nst::teensy::Color565>(colors_[i]);
			std::uint16_t text_color{};

			frame_.drawRoundRect(x, y_, square_width, square_width,
			                     square_radius - 1, ILI9341_DARKGREY);

			if (color_565.hex() != 0) {
				frame_.fillRoundRect(x + 1, y_ + 1, square_width - 2,
				                     square_width - 2, square_radius,
				                     color_565.hex());
			} else {
				text_color = ILI9341_DARKGREY;
			}

			Text label({label_text, text_color, 1}, 0, 0, frame_);
			label.center_x(x, square_width);
			label.center_y(y_, square_width);
			label.draw();
		}
	}

	constexpr static auto square_width = 26;
	constexpr static auto square_radius = 6;
	constexpr static auto spacing_px = 7;
	constexpr static auto text_x_offset = 0;
	constexpr static auto text_y_offset = 1;

  private:
	const ModulePortNames &labels_;
	const std::array<nst::teensy::ColorRGB, limits::max_in_ports> &colors_;
};

class ModuleDisplay : public ScreenElement {
  public:
	ModuleDisplay(
	    const Displayable &module,
	    const std::array<std::uint8_t, limits::max_module_ctrls> &ctrl_vals,
	    const std::array<nst::teensy::ColorRGB, limits::max_in_ports>
	        &in_colors,
	    const std::array<nst::teensy::ColorRGB, limits::max_out_ports>
	        &out_colors,
	    GFXcanvas16 &frame)
	    : ScreenElement{frame_width, frame_height, frame},
	      name_{{module.display_text().text, module.display_text().color,
	             name_size},
	            0,
	            65,
	            frame},
	      ctrl_labels_{module.display_info().ctrl_names}, ctrl_vals_{ctrl_vals},
	      inputs_{module.display_info().in_names, in_colors, 30, 25, frame},
	      outputs_{module.display_info().out_names, out_colors, 30, 110,
	               frame} {
		name_.center_x();
	}

	void draw() const {
		frame_.drawRoundRect(name_.x() - 2, name_.y() - 2, name_.width() + 4,
		                     name_.height() + 2, 3, name_.color());
		name_.draw();
		inputs_.draw();
		outputs_.draw();
		Text::print({"i->", 0x606060, 1}, 10, 39, frame_);
		Text::print({"<-o", 0x606060, 1}, 10, 126, frame_);
		draw_knobs();
	}

  private:
	void draw_knobs() const {
		constexpr static auto knobs_y = 175;
		constexpr static auto spacing_px = 24;

		for (std::size_t i{}; i < 4; ++i) {
			const int knob_x =
			    Knob::radius + spacing_px + (Knob::radius + spacing_px * 2) * i;

			const auto turn_amt = static_cast<float>(ctrl_vals_[i]) / 255.0f;

			if (ctrl_labels_[i]) {
				Knob{knob_x, knobs_y, turn_amt, ctrl_labels_[i], frame_}.draw();
			} else {
				frame_.drawCircle(knob_x, knobs_y, Knob::radius * 0.85,
				                  ILI9341_DARKGREY);
			}
		}
	}

  private:
	constexpr static auto name_size = 2;
	Text name_;
	const ModuleControlNames &ctrl_labels_;
	const std::array<std::uint8_t, limits::max_module_ctrls> &ctrl_vals_;
	PortsDisplay inputs_;
	PortsDisplay outputs_;
};

class BankDisplayPage : public ScreenElement {
  public:
	BankDisplayPage(const char *name, const char *description,
	                nst::teensy::ColorRGB color, GFXcanvas16 &frame)
	    : ScreenElement{frame_width, frame_height, frame},
	      module_name_{
	          {name, color, module_name_size}, x(), module_name_y, frame},
	      description_{
	          {description, 0x606060, description_size},
	          x(),
	          static_cast<std::uint16_t>(module_name_.y() + spacing_px),
	          frame} {
		module_name_.center_x();
		description_.center_x();
	}

	void draw() const {
		module_name_.draw();
		description_.draw();

		Text tip{
		    {"press an open square to create", 0x606060, 1}, 50, 200, frame_};
		tip.center_x();
		frame_.drawRoundRect(module_name_.x(), module_name_.y(),
		                     module_name_.width(), module_name_.height(), 2,
		                     module_name_.color());
		tip.draw();
	}

	static constexpr std::uint8_t module_name_size = 2;
	static constexpr std::uint8_t description_size = 1;

	static constexpr std::uint8_t module_name_y = 70;
	static constexpr std::uint8_t spacing_px = 60;

  private:
	Text module_name_;
	Text description_;
};

inline void draw_down_arrow(std::uint16_t start_x, std::uint16_t start_y,
                            std::uint16_t end_x, std::uint16_t end_y,
                            std::uint16_t color565, GFXcanvas16 &frame) {
	frame.drawFastVLine(start_x, start_y, end_y - start_y, color565);
	frame.drawFastVLine(start_x + 1, start_y, end_y - start_y, color565);
	frame.drawFastVLine(start_x - 1, start_y, end_y - start_y, color565);

	frame.setTextSize(1);
	frame.setTextColor(color565);
	frame.setCursor(end_x - 7, end_y - 2);
	frame.print("V");
}

// class PatchDisplayPage : public ScreenElement {
//   public:
// 	PatchDisplayPage(ColoredText src_name, ColoredText dst_name,
// 	                 ColoredText src_port, ColoredText dst_port,
// 	                 GFXcanvas16 &frame)
// 	    : ScreenElement{frame_width, frame_height, frame},
// 	      src_name_{{src_name.text, src_name.color, 2}, x(), 50, frame},
// 	      dst_name_{{dst_name.text, src_name.color, 2}, x(), 150, frame},
// 	      src_port_name_{{src_port.text, src_port.color, 1}, 15, y(), frame},
// 	      dst_port_name_{{dst_port.text, src_port.color, 1}, 15, y(), frame} {
// 		src_name_.center_x();
// 		dst_name_.center_x();
// 		src_port_name_.center_y(src_name_);
// 		dst_port_name_.center_x(src_port_name_);
// 		dst_port_name_.center_y(dst_name_);
// 	}

// 	void draw() const {
// 		src_name_.draw();
// 		dst_name_.draw();
// 		src_port_name_.draw();
// 		dst_port_name_.draw();

// 		const auto src_port_x = src_port_name_.x();
// 		const auto src_port_y = src_port_name_.y();
// 		const auto src_port_width = src_port_name_.width();
// 		const auto src_port_height = src_port_name_.height();
// 		const auto src_rect_x =
// 		    ScreenElement::centered_x(square_width, src_port_x, src_port_width);
// 		const auto src_rect_y = ScreenElement::centered_y(
// 		    square_width, src_port_y, src_port_height);

// 		const auto dst_port_x = dst_port_name_.x();
// 		const auto dst_port_y = dst_port_name_.y();
// 		const auto dst_port_width = dst_port_name_.width();
// 		const auto dst_port_height = dst_port_name_.height();
// 		const auto dst_rect_x =
// 		    ScreenElement::centered_x(square_width, dst_port_x, dst_port_width);
// 		const auto dst_rect_y = ScreenElement::centered_y(
// 		    square_width, dst_port_y, dst_port_height);

// 		frame_.drawRoundRect(src_rect_x, src_rect_y, square_width, square_width,
// 		                     5, src_name_.color());
// 		frame_.drawRoundRect(dst_rect_x, dst_rect_y, square_width, square_width,
// 		                     5, dst_name_.color());

// 		const auto arrow_x1 = src_port_x + (src_port_width / 2);
// 		const auto arrow_y1 = src_port_y + src_port_height + 5;
// 		const auto arrow_x2 = dst_port_x + (dst_port_width / 2);
// 		const auto arrow_y2 = dst_port_y - 5;

// 		draw_down_arrow(arrow_x1, arrow_y1, arrow_x2, arrow_y2,
// 		                src_name_.color(), frame_);
// 	}

//   private:
// 	constexpr static auto square_width = 26;
// 	Text src_name_;
// 	Text dst_name_;
// 	Text src_port_name_;
// 	Text dst_port_name_;
// };

template <std::size_t N> class OscilloscopeFrame : public ScreenElement {
	using SampleBuffer = std::array<float, N>;

  public:
	OscilloscopeFrame(const SampleBuffer &buffer, GFXcanvas16 &frame)
	    : ScreenElement{frame_width, frame_height, frame}, buffer_{buffer} {}

	void draw() const {
		frame_.fillScreen(0);

		frame_.drawRoundRect(window_x, window_y, window_width, window_height,
		                     20, border_color);
		frame_.drawFastHLine(window_x, window_y + window_height / 2,
		                     window_width, zero_line_color);

		Text title{
		    {"scope", nst::teensy::ColorRGB{ILI9341_CYAN}, 1}, 0, 6, frame_};
		title.center_x();
		title.draw();

		int prev_x{};
		int prev_y{};

		for (std::size_t i{}; i < buffer_.size(); i += downsample) {
			const auto sample = buffer_[i];
			const auto percent_drawn =
			    static_cast<float>(i) / (buffer_.size() - 1);
			const auto x = (window_x + 1) +
			               static_cast<int>(percent_drawn * (window_width - 1));
			const auto y = (window_height / 2) -
			               (window_height / 2) * (sample * waveform_scale) +
			               window_y;

			if (i == 0) {
				prev_x = x;
				prev_y = y;
				continue;
			}

			if (prev_x == x && prev_y == y) {
				continue;
			}

			const auto color = (sample <= -1.0f || sample >= 1.0f)
			                       ? clipping_color
			                       : safe_color;

			frame_.drawLine(prev_x, prev_y, x, y, color);
			prev_x = x;
			prev_y = y;
		}
	}

  private:
	constexpr static auto downsample = 8U;
	constexpr static auto waveform_scale = 0.7f;
	constexpr static auto window_scale = 0.85f;

	constexpr static auto window_width = frame_width * window_scale;
	constexpr static auto window_height = frame_height * window_scale;
	constexpr static auto window_x = centered_x(window_width, 0, frame_width);
	constexpr static auto window_y =
	    centered_y(window_height, 0, frame_height) + 7;

	constexpr static auto zero_line_color = ILI9341_DARKGREY;
	constexpr static auto border_color = ILI9341_DARKCYAN;
	constexpr static auto safe_color = ILI9341_GREEN;
	constexpr static auto clipping_color = ILI9341_RED;

	const SampleBuffer &buffer_;
};

class KeyboardElement : public ScreenElement {
  public:
	KeyboardElement(const char *current_text, GFXcanvas16 &frame)
	    : ScreenElement{0, 60, 0, 0, frame},
	      cur_text_{
	          {current_text, nst::teensy::to_rgb_hex(ILI9341_LIGHTGREY), 2},
	          0,
	          0,
	          frame} {
		width_ = (key_width + key_spacing) * 8 - key_width;
		height_ = (key_width + key_spacing) * 5 + cur_text_.height() - 15;
		center_x();
		cur_text_.center_x();
		cur_text_.set_x(y_ - cur_text_.height() + 1);
	}

	void draw() const {
		constexpr static auto digits_start = 26U;
		constexpr static auto backspace_idx = 37U;
		constexpr static auto enter_idx = 38U;
		constexpr static auto escape_idx = 39U;

		frame_.fillScreen(0);
		cur_text_.draw();

		for (std::size_t key_idx{}; key_idx < num_keys; ++key_idx) {
			std::uint16_t key_x =
			    x_ + (key_idx % 8) * (key_width + key_spacing);
			std::uint16_t key_y =
			    y_ + (key_idx / 8) * (key_width + key_spacing);

			const auto color = [key_idx]() -> std::uint16_t {
				if (key_idx >= digits_start && key_idx < backspace_idx) {
					return ILI9341_LIGHTGREY;
				} else if (key_idx == backspace_idx) {
					return ILI9341_DARKGREY;
				} else if (key_idx == enter_idx) {
					return ILI9341_GREEN;
				} else if (key_idx == escape_idx) {
					return ILI9341_RED;
				} else {
					return (key_idx % 2 == 0) ? ILI9341_DARKCYAN : ILI9341_CYAN;
				}
			}();

			frame_.fillRoundRect(key_x, key_y, key_width, key_width, key_radius,
			                     color);

			Text key_label{
			    {key_labels[key_idx], ILI9341_BLACK, 1}, 0, 0, frame_};
			key_label.center_x(key_width, key_x);
			key_label.center_y(key_width, key_y);
			key_label.draw();
		}
	}

	constexpr static auto key_label(std::size_t index) {
		return key_labels[index];
	}

  private:
	Text cur_text_;

	constexpr static auto key_width = 26;
	constexpr static auto key_radius = 6;
	constexpr static auto key_spacing = 7;

	constexpr static auto text_x_offset = -15;
	constexpr static auto text_y_offset = 1;
	constexpr static auto text_size = 2U;

	constexpr static auto num_keys = 40U;
	constexpr static auto num_rows = num_keys / 7;

	inline constexpr static auto key_labels FLASHMEM =
	    std::array<const char *, num_keys>{
	        "a", "b", "c", "d", "e", "f", "g", "h",   "i", "j",
	        "k", "l", "m", "n", "o", "p", "q", "r",   "s", "t",
	        "u", "v", "w", "x", "y", "z", "0", "1",   "2", "3",
	        "4", "5", "6", "7", "8", "9", "-", "del", ">", "X"};
};

class PatchDisplayPage : public ScreenElement {
	constexpr static auto text_size = 2;
	constexpr static auto text_spacing = 160;

	constexpr static auto ports_y_offset = 5;

	constexpr static auto arrowhead_y_offset = -7;
	constexpr static auto arrowhead_x_offset = -2;

	constexpr static nst::teensy::Color565 unpatched_wire_color =
	    ILI9341_DARKGREY;

  public:
	PatchDisplayPage(
	    const Displayable &src, const Displayable &dst,
	    const std::array<nst::teensy::ColorRGB, limits::max_out_ports>
	        &src_out_colors,
	    const std::array<nst::teensy::ColorRGB, limits::max_in_ports>
	        &dst_in_colors,
	    int src_port, int dst_port, bool is_patched, GFXcanvas16 &frame)
	    : ScreenElement{0, 0, frame_width, frame_height, frame}, src_{src},
	      dst_{dst}, src_out_colors_{src_out_colors},
	      dst_in_colors_{dst_in_colors}, src_port_{src_port},
	      dst_port_{dst_port}, is_patched_{is_patched} {}

	void draw() const {
		const auto [dst_text, dst_color] = dst_.display_text();
		const auto [src_text, src_color] = src_.display_text();

		Text dst_name{{dst_text, dst_color, text_size}, 0, 0, frame_};
		Text src_name{{src_text, src_color, text_size},
		              0,
		              (static_cast<int>(frame_height) - text_spacing - dst_name.height()) / 2,
		              frame_};

		src_name.center_x();
		dst_name.center_x();
		dst_name.set_y(src_name.y() + text_spacing);

		PortsDisplay src_outputs{
		    src_.display_info().out_names, src_out_colors_, 0,
		    src_name.y() + src_name.height() + ports_y_offset, frame_};
		PortsDisplay dst_inputs{
		    dst_.display_info().in_names, dst_in_colors_, 0,
		    dst_name.y() - dst_name.height() - ports_y_offset, frame_};

		src_outputs.center_x();
		dst_inputs.center_x();

		src_name.draw();
		dst_name.draw();
		src_outputs.draw();
		dst_inputs.draw();

		int16_t wire_start_x =
		    src_outputs.x() +
		    (PortsDisplay::square_width + PortsDisplay::spacing_px) *
		        src_port_ +
		    (PortsDisplay::square_width / 2);

		int16_t wire_start_y = src_outputs.y() + PortsDisplay::square_width;

		int16_t wire_end_x =
		    dst_inputs.x() +
		    (PortsDisplay::square_width + PortsDisplay::spacing_px) *
		        dst_port_ +
		    (PortsDisplay::square_width / 2);

		int16_t wire_end_y = dst_inputs.y();

		is_patched_
		    ? draw_patched(wire_start_x, wire_start_y, wire_end_x, wire_end_y)
		    : draw_unpatched(wire_start_x, wire_start_y, wire_end_x,
		                     wire_end_y);
	}

	void draw_patched(int16_t start_x, int16_t start_y, int16_t end_x,
	                  int16_t end_y) const {
		int16_t midpoint_y = (end_y + start_y) / 2;

		const auto color = nst::teensy::to_565_hex(src_.display_text().color);

		if (start_x == end_x) {
			frame_.drawFastVLine(start_x, start_y, end_y - start_y, color);
			frame_.drawFastVLine(start_x + 1, start_y, end_y - start_y, color);
			frame_.drawFastVLine(start_x - 1, start_y, end_y - start_y, color);
		} else {
			frame_.drawFastVLine(start_x, start_y, midpoint_y - start_y, color);
			frame_.drawFastHLine(start_x, midpoint_y, end_x - start_x, color);
			frame_.drawFastVLine(end_x, midpoint_y, end_y - midpoint_y, color);

			frame_.drawFastVLine(start_x + 1, start_y, midpoint_y - start_y,
			                     color);
			frame_.drawFastHLine(start_x, midpoint_y + 1, end_x - start_x,
			                     color);
			frame_.drawFastVLine(end_x + 1, midpoint_y, end_y - midpoint_y,
			                     color);

			frame_.drawFastVLine(start_x - 1, start_y, midpoint_y - start_y,
			                     color);
			frame_.drawFastHLine(start_x, midpoint_y - 1, end_x - start_x,
			                     color);
			frame_.drawFastVLine(end_x - 1, midpoint_y, end_y - midpoint_y,
			                     color);
		}
		// Arrowhead
		frame_.setTextSize(1);
		frame_.setTextColor(color);
		frame_.setCursor(end_x + arrowhead_x_offset,
		                 end_y + arrowhead_y_offset);
		frame_.print("V");
	}

	void draw_unpatched(int16_t start_x, int16_t start_y, int16_t end_x,
	                    int16_t end_y) const {
		frame_.setTextSize(1);
		frame_.setTextColor(ILI9341_RED);

		frame_.setCursor(start_x + arrowhead_x_offset,
		                 start_y + PortsDisplay::square_width / 2);
		frame_.print("X");

		frame_.setCursor(end_x + arrowhead_x_offset, end_y);
		frame_.print("X");
	}

  private:
	const Displayable &src_;
	const Displayable &dst_;
	const std::array<nst::teensy::ColorRGB, limits::max_out_ports>
	    &src_out_colors_;
	const std::array<nst::teensy::ColorRGB, limits::max_in_ports>
	    &dst_in_colors_;
	int src_port_;
	int dst_port_;
	bool is_patched_;
};
} // namespace ui
} // namespace sndbx

#endif