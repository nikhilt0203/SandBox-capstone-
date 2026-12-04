#include <Arduino.h>
#include <Audio.h>
#include <AudioStream.h>
#pragma once

namespace sndbx {
// Modulates the amplitude of the input signal based on a control signal input
class AudioEffectVCA : public AudioStream {
  public:
	AudioEffectVCA() : AudioStream{2, input_queue_array_} {}

	~AudioEffectVCA() { SAFE_RELEASE_INPUTS(); }

	void cv_amount(float coeff) { coeff_ = coeff; }

	void gain(float gain) { gain_ = gain; }

	void update() override {
		audio_block_t *sig_block = receiveWritable(0);
		audio_block_t *cv_block = receiveReadOnly(1);

		if (!sig_block) {
			if (cv_block) {
				release(cv_block);
			}
			return;
		}

		if (!cv_block) {
			transmit(sig_block, 0);
			release(sig_block);
			return;
		}

		for (size_t i{}; i < AUDIO_BLOCK_SAMPLES; i++) {
			const auto sig_sample = sig_block->data[i] / 32767.0f;
			const auto cv_sample = cv_block->data[i] / 32767.0f;

			float out_sample = sig_sample * (1.0f - coeff_) +
			                   (sig_sample * cv_sample * coeff_);

			sig_block->data[i] = out_sample * gain_ * 32767.0f;
		}

		transmit(sig_block, 0);
		release(sig_block);
		release(cv_block);
	}

  private:
	audio_block_t *input_queue_array_[2];
	float coeff_{0.5f};
	float gain_{1.0f};
};

} // namespace sndbx