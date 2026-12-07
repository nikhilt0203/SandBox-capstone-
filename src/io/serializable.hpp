#ifndef SANDBOX_SERIALIZABLE_HPP_
#define SANDBOX_SERIALIZABLE_HPP_

#include "config/config.hpp"
#include <SD.h>

namespace sndbx {
class Serializable {
  public:
	virtual ~Serializable() = default;

	virtual void serialize(File &file) const = 0;
	virtual void deserialize(File &file) = 0;
};

template <typename... Params>
void save_params(File &file, const Params &...params) {
	(file.println(normalized(params), 8), ...);
}

template <typename... Params> void load_params(File &file, Params &...params) {
	(denormalize(params, file.parseFloat()), ...);
}

} // namespace sndbx

#endif
