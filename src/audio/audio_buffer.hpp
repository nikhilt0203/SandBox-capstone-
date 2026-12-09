#ifndef SANDBOX_AUDIO_BUFFER_HPP_
#define SANDBOX_AUDIO_BUFFER_HPP_

#include <Audio.h>

namespace sndbx {
template <std::size_t N> class AudioBuffer : public AudioStream {
  public:
	AudioBuffer() : AudioStream(1, input_) {}
	~AudioBuffer() { SAFE_RELEASE_INPUTS(); }

	void update() override {
		audio_block_t *block = receiveReadOnly(0);
		if (!block) {
			return;
		}

		for (std::size_t i{}; i < AUDIO_BLOCK_SAMPLES; ++i) {
			if (index_ < buffer_.size()) {
				buffer_[index_++] = block->data[i] / 32767.0f;
			}
		}

		transmit(block, 0);
		release(block);
	}

	[[nodiscard]] bool is_full() const { return index_ == buffer_.size() - 1; }

	[[nodiscard]] const auto flush() {
		index_ = 0;
		return buffer_;
	}

  private:
	audio_block_t *input_[1];
	std::size_t index_{};
	std::array<float, N> buffer_{};
};

} // namespace sndbx

#endif