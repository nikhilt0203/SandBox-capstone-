#ifndef SANDBOX_SD_CARD_HPP_
#define SANDBOX_SD_CARD_HPP_

#include <SD.h>

namespace sndbx::sd_card {

[[nodiscard]] inline bool init() { return SD.begin(BUILTIN_SDCARD); }

// Func takes a File &
template <typename Func>
void for_each_in_directory(const char *path, Func &&f) {
	if (!SD.exists(path)) {
		return;
	}
	auto dir = SD.open(path, FILE_READ);
	auto file = dir.openNextFile();

	while (file) {
		std::forward<Func>(f)(file);
		file = dir.openNextFile();
	}
}

// Func takes (const char *, std::size_t). first param is the line, second is
// the length.
template <typename Func> void for_each_line(File &file, Func &&f) {
	constexpr static auto line_max = 64U;
	char line[line_max];
	while (file.available()) {
		const auto len = file.readBytesUntil('\n', line, line_max);
		line[len] = '\0';
		std::forward<Func>(f)((const char *)line, len);
	}
}
} // namespace sndbx::sd_card

namespace sndbx {
inline bool parse_float(const char *first, const char *last, float &result) {
	bool negative = false;

	if (first < last && (*first == '-' || *first == '+')) {
		negative = (*first == '-');
		++first;
	}

	uint32_t integer = 0;
	float fraction = 0.0f;
	float scale = 0.1f;

	bool has_digit = false;

	while (first < last && *first >= '0' && *first <= '9') {
		integer = integer * 10 + (*first - '0');
		++first;
		has_digit = true;
	}

	if (first < last && *first == '.') {
		++first;

		while (first < last && *first >= '0' && *first <= '9') {
			fraction += (*first - '0') * scale;
			scale *= 0.1f;
			++first;
			has_digit = true;
		}
	}

	if (!has_digit || first != last) {
		return false;
	}

	result = static_cast<float>(integer) + fraction;

	if (negative) {
		result = -result;
	}
	return true;
}
} // namespace sndbx

#endif