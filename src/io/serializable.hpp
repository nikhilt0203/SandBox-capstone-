#ifndef SANDBOX_SERIALIZABLE_HPP_
#define SANDBOX_SERIALIZABLE_HPP_

#include "config/config.hpp"
#include "modules/factory/module_types.hpp"
#include <nst/inplace_vector.hpp>

namespace sndbx {

struct SerializationBuffer {
	void write(std::byte b) {
		assert(size_ + 1 < data_.size());
		data_[++size_] = b;
	}
	[[nodiscard]] auto read() { return data_[--size_]; }

	const auto data() const { return data_.data(); }
	auto data() { return data_.data(); }

	auto size() const { return size_; }

  private:
	std::array<std::byte, limits::serialization_buffer_max> data_{};
	std::size_t size_{};
};

class Serializable {
  public:
	virtual ~Serializable() = default;

	virtual void serialize(SerializationBuffer &sb) const = 0;
	virtual void deserialize(SerializationBuffer &sb) = 0;
};

template <typename... Params>
void save_params(SerializationBuffer &sb, const Params &...params) {
	(sb.write(static_cast<std::byte>(
	     normalized(params) *
	     static_cast<float>(std::numeric_limits<std::byte>::max()))),
	 ...);
}

template <typename... Params>
void load_params(SerializationBuffer &sb, Params &...params) {
	(denormalize(params, static_cast<float>(sb.read()) /
	                         static_cast<float>(
	                             std::numeric_limits<std::byte>::max())),
	 ...);
}

} // namespace sndbx

#endif
