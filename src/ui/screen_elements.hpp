#ifndef SANDBOX_SCREEN_ELEMENTS_HPP_
#define SANDBOX_SCREEN_ELEMENTS_HPP_

#include <charconv>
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
	struct Fields {
		const char *text;
		nst::teensy::ColorRGB color;
		int size;
		int x;
		int y;
	};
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
		frame_.print(text_);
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

class Dialog : public ScreenElement {
	static constexpr auto title_size = 2;
	static constexpr auto message_size = 1;
	static constexpr auto spacing_px = 10;

  public:
	Dialog(const char *title, const char *message, nst::teensy::ColorRGB color,
	       GFXcanvas16 &frame)
	    : UIElement{frame_width, frame_height, frame},
	      title_{{title, color, title_size}, 0, 0, frame_},
	      message_{{message, color, message_size}, 0, 0, frame_} {
		title_.center_x();
		title_.center_y();
		title_.set_y(title_.y() - (spacing_px + message_.height()) / 2);

		message_.center_x();
		message_.center_y();
		message_.set_y(message_.y() + (spacing_px + title_.height()) / 2);
	}

	void draw() const {
		title_.draw();
		message_.draw();
	}

  private:
	Text title_;
	Text message_;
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
		Text::print({"->", 0x606060, 1}, 10, 39, frame_);
		Text::print({"<-", 0x606060, 1}, 10, 126, frame_);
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
	      cur_text_{{current_text, nst::teensy::to_rgb(ILI9341_LIGHTGREY), 1},
	                0,
	                0,
	                frame} {
		width_ = key_width * 8 + key_spacing * 7;
		height_ = key_width * 5 + key_spacing * 4 + cur_text_.height() - 15;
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
			key_label.center_x(key_x, key_width);
			key_label.center_y(key_y, key_width);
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
	constexpr static auto text_size = 1;
	constexpr static auto text_spacing = 120;

	constexpr static auto ports_y_offset = 5;

	constexpr static auto arrowhead_x_offset = 7;

	constexpr static nst::teensy::Color565 unpatched_wire_color =
	    ILI9341_DARKGREY;

  public:
	struct Fields {
		const Displayable &src;
		const Displayable &dst;
		const std::array<nst::teensy::ColorRGB, limits::max_out_ports>
		    &out_colors;
		const std::array<nst::teensy::ColorRGB, limits::max_in_ports>
		    &in_colors;
		int out_port;
		int in_port;
		bool is_patched;
	};

	PatchDisplayPage(Fields f, GFXcanvas16 &frame)
	    : ScreenElement{0, 0, frame_width, frame_height, frame}, src_{f.src},
	      dst_{f.dst}, src_out_colors_{f.out_colors},
	      dst_in_colors_{f.in_colors}, src_port_{f.out_port},
	      dst_port_{f.in_port}, is_patched_{f.is_patched} {}

	void draw() const {
		const auto [dst_text, dst_color] = dst_.display_text();
		const auto [src_text, src_color] = src_.display_text();

		Text dst_name{{dst_text, dst_color, text_size}, 0, 0, frame_};
		Text src_name{{src_text, src_color, text_size},
		              0,
		              (static_cast<int>(frame_height) - text_spacing -
		               dst_name.height()) /
		                  2,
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
		frame_.drawRoundRect(src_name.x() - 2, src_name.y() - 2,
		                     src_name.width() + 4, src_name.height() + 2, 3,
		                     src_name.color());
		frame_.drawRoundRect(dst_name.x() - 2, dst_name.y() - 2,
		                     dst_name.width() + 4, dst_name.height() + 2, 3,
		                     dst_name.color());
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
		const auto midpoint_y = (start_y + end_y) / 2;
		const auto color = nst::teensy::to_565_hex(src_.display_text().color);

		const auto draw_wire = [&](int16_t offset) {
			const auto src_top = min(start_y, midpoint_y);
			const auto src_height = std::abs(midpoint_y - start_y) + 1;
			frame_.drawFastVLine(start_x + offset, src_top, src_height, color);

			const auto left_x = min(start_x, end_x);
			const auto width = abs(end_x - start_x) + 1;
			frame_.drawFastHLine(left_x, midpoint_y + offset, width, color);

			const auto dst_top = min(midpoint_y, end_y);
			const auto dst_height = abs(end_y - midpoint_y) + 1;
			frame_.drawFastVLine(end_x + offset, dst_top, dst_height, color);
		};

		draw_wire(0);
		draw_wire(1);
		draw_wire(-1);

		// Arrowhead
		frame_.setTextSize(1);
		frame_.setTextColor(color);
		frame_.setCursor(end_x - arrowhead_x_offset, end_y);
		frame_.print("V");
	}

	void draw_unpatched(int16_t start_x, int16_t start_y, int16_t end_x,
	                    int16_t end_y) const {
		frame_.setTextSize(1);
		frame_.setTextColor(ILI9341_RED);

		frame_.setCursor(start_x - 3, start_y + PortsDisplay::square_width / 2);
		frame_.print("X");

		frame_.setCursor(end_x - 3, end_y);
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

class DirectoryDisplayPage : public ScreenElement {
	static constexpr auto text_size = 2;

	static constexpr auto filename_color = ILI9341_YELLOW;
	static constexpr auto fileindex_color = ILI9341_LIGHTGREY;

	static constexpr auto spacing_px = 20;
	static constexpr auto text_start_x = 20;
	static constexpr auto tip_text_y = 40;

  public:
	DirectoryDisplayPage(const char *filename, std::size_t file_idx,
	                     GFXcanvas16 &frame)
	    : ScreenElement{frame_width, frame_height, frame}, filename_{filename},
	      file_idx_{file_idx} {}

	void draw() const {
		constexpr static auto dark_gray = nst::teensy::to_rgb(ILI9341_DARKGREY);
		Text file_name({filename_, dark_gray, 1}, 0, tip_text_y, frame_);

		char buffer[12];
		auto [ptr, _] =
		    std::to_chars(buffer, buffer + sizeof(buffer) - 1, file_idx_);
		*ptr = '\0';
		Text file_index({buffer, dark_gray, 1}, 0, 0, frame_);

		file_name.center_y();
		file_name.center_x();
		file_index.center_y();
		file_index.center_x(0, file_name.x());

		frame_.drawRect(file_index.x() - 5, file_index.y() - 5,
		                file_index.width() + 10, file_index.height() + 10,
		                fileindex_color);

		Text tip({"Press LOAD to load patch", dark_gray, 1}, 0, tip_text_y,
		         frame_);
		tip.center_x();

		Text tip2({"Scroll with knob 1", dark_gray, 1}, 0,
		          frame_height - tip_text_y - 10, frame_);

		tip2.center_x();
		tip2.set_x(tip2.x() - Knob::width / 2);

		Knob knob(tip2.x() + tip2.width() + Knob::width, tip2.y() + 10, 0.0f,
		          "", frame_);
		file_name.draw();
		file_index.draw();
		tip.draw();
		tip2.draw();
		knob.draw();
	}

  public:
	const char *filename_;
	std::size_t file_idx_;
};
} // namespace ui
} // namespace sndbx

#endif