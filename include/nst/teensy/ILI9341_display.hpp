#ifndef NST_ILI9341_DISPLAY_HPP_
#define NST_ILI9341_DISPLAY_HPP_

#include <array>
#include <cstdint>
#include <cstring>

#include "Adafruit_ILI9341.h"
#include "nst/pin.hpp"

namespace nst::teensy {

class TFT {
  public:
	static constexpr std::size_t width = 320;
	static constexpr std::size_t height = 240;

	TFT(nst::pin cs_pin, nst::pin dc_pin)
	    : tft_(cs_pin.num, dc_pin.num), buffer1_{width, height},
	      buffer2_{width, height}, double_buffer_{&buffer1_, &buffer2_} {
		static unsigned count = 0;
		Serial.printf("TFT constructor #%u\n", ++count);

		Serial.printf("buffer1: %p\n", buffer1_.getBuffer());
		Serial.printf("buffer2: %p\n", buffer2_.getBuffer());

		tft_.begin();
		tft_.setRotation(3);
		tft_.fillScreen(0);

		if (!buffer1_.getBuffer() || !buffer2_.getBuffer()) {
			Serial.println("buffer allocation failed");
		}
	}

	TFT(const TFT &) = delete;
	TFT &operator=(const TFT &) = delete;
	TFT(TFT &&) = delete;
	TFT &operator=(TFT &&) = delete;

	void render_frame() {
		auto &prev_buffer = *double_buffer_[1];
		auto &cur_buffer = *double_buffer_[0];

		const auto prev_data = prev_buffer.getBuffer();
		const auto cur_data = cur_buffer.getBuffer();

		constexpr static auto row_size_bytes =
		    sizeof(std::uint16_t) * TFT::width;

		for (std::size_t row{}; row < TFT::height; ++row) {
			const auto row_offset = TFT::width * row;
			const auto cur_row = cur_data + row_offset;
			const auto prev_row = prev_data + row_offset;

			const auto row_diff =
			    std::memcmp(cur_row, prev_row, row_size_bytes);

			if (row_diff) {
				tft_.drawRGBBitmap(0, row, cur_row, TFT::width, 1);
				std::memcpy(prev_row, cur_row, row_size_bytes);
			}
		}

		auto *tmp = double_buffer_[0];
		double_buffer_[0] = double_buffer_[1];
		double_buffer_[1] = tmp;
	}

	void clear() { current_frame().fillScreen(0); }

	[[nodiscard]] GFXcanvas16 &current_frame() { return *double_buffer_[0]; }
	[[nodiscard]] const GFXcanvas16 &current_frame() const {
		return *double_buffer_[0];
	}

	// Applies a function that takes a GFXcanvas16* as an argument to both
	// frame buffers
	template <typename Func> void modify_canvas(Func &&f) {
		for (auto b : double_buffer_) {
			f(*b);
		}
	}

	[[nodiscard]] const auto &tft() const { return tft_; }
	[[nodiscard]] auto &tft() { return tft_; }

  private:
	Adafruit_ILI9341 tft_;
	GFXcanvas16 buffer1_;
	GFXcanvas16 buffer2_;
	std::array<GFXcanvas16 *, 2> double_buffer_;
};

} // namespace nst::teensy

#endif