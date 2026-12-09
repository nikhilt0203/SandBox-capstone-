#ifndef SANDBOX_AUDIO_TRIGGER_HPP_
#define SANDBOX_AUDIO_TRIGGER_HPP_

#include <Arduino.h>
#include <AudioStream.h>

// Outputs a trigger signal via the on() method
class AudioTriggerOutput : public AudioStream {
  public:
	AudioTriggerOutput() : AudioStream(1, input_) {}

	~AudioTriggerOutput() { SAFE_RELEASE_INPUTS(); }

	void update() override {
		audio_block_t *out_block = allocate();
		if (!out_block) {
			return;
		}

		const int16_t sample = on_ ? 32767 : 0;
		for (size_t i{}; i < AUDIO_BLOCK_SAMPLES; ++i) {
			out_block->data[i] = sample;
		}

		if (on_) {
			off();
		}
		transmit(out_block, 0);
		release(out_block);
	}

	void on() { on_ = true; }
	void off() { on_ = false; }

  private:
	audio_block_t *input_[1];
	volatile bool on_{false};
};

#endif