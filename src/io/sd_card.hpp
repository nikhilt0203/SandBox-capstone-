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
	if (!dir || !dir.isDirectory()) {
		return;
	}

	while (auto file = dir.openNextFile()) {
		std::forward<Func>(f)(file);
		file.close();
	}
	dir.close();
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

// rewind the directory and iterate to the file at index 'index'
inline bool get_file_at(File &dir, std::size_t index, char *buffer,
                        std::size_t size) {
	dir.rewindDirectory();

	std::size_t cur{};
	while (auto file = dir.openNextFile()) {
		if (!file.isDirectory()) {
			if (cur == index) {
				const auto name = file.name();
				const auto len = strlen(name);
				if (len >= size) {
					file.close();
					return false;
				}
				memcpy(buffer, name, len + 1);
				file.close();
				return true;
			}
			++cur;
		}
		file.close();
	}
	return false;
}
} // namespace sndbx::sd_card

namespace sndbx {
inline bool parse_float(const char *first, const char *last, float &result) {
	bool negative = false;

	if (first < last && (*first == '-' || *first == '+')) {
		negative = (*first == '-');
		++first;
	}

	std::uint32_t integer = 0;
	float frac = 0.0f;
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
			frac += (*first - '0') * scale;
			scale *= 0.1f;
			++first;
			has_digit = true;
		}
	}

	if (!has_digit || first != last) {
		return false;
	}

	result = static_cast<float>(integer) + frac;

	if (negative) {
		result = -result;
	}
	return true;
}
} // namespace sndbx

#endif