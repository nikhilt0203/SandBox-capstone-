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

#endif