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
} // namespace sndbx::sd_card

#endif