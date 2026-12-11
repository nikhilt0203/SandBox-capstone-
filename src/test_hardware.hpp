#include "config/pinouts.hpp"
#include <Audio.h>
#include <nst/inplace_vector.hpp>
#include <nst/teensy/ILI9341_display.hpp>
#include <nst/teensy/trellis.hpp>
#include <nst/teensy/trellis_led_display.hpp>

nst::teensy::TFT screen{sndbx::pinouts::tft_cs, sndbx::pinouts::tft_dc};
nst::inplace_vector<nst::teensy::TrellisEvent, 10> queue;

auto keypad =
    nst::teensy::make_multitrellis<sndbx::pinouts::trellis_addrs>(queue);

auto leds = nst::teensy::TrellisLEDDisplay<Adafruit_MultiTrellis, 8, 8>{
    keypad.multitrellis()};

AudioControlSGTL5000 audio_shield;
AudioSynthWaveformSine sine;
AudioOutputI2S i2s;
AudioConnection conn;

void test_screen() {
	screen.current_frame().fillScreen(ILI9341_RED);
	screen.render_frame();
	delay(1000);
	screen.current_frame().fillScreen(ILI9341_GREEN);
	screen.render_frame();
	delay(1000);
	screen.current_frame().fillScreen(ILI9341_BLUE);
	screen.render_frame();
	delay(1000);
}

void handle_evt(nst::teensy::TrellisEvent evt) { Serial.println(evt.key_num); }

void update() {
	keypad.poll();
	while (!queue.is_empty()) {
		handle_evt(queue.pop());
	}
}

void test_leds() {
	leds.clear();
	for (std::size_t i{}; i < leds.num_leds; ++i) {
		leds.draw_pixel(i, nst::teensy::ColorRGB{0x0000FF});
		leds.render_frame();
		delay(100);
	}
}

void audio_setup() {
	AudioMemory(10);
	audio_shield.enable();
	audio_shield.volume(0.5f);
	sine.amplitude(0.5f);
	sine.frequency(440.0f);
}

void test_speakers() {
	conn.connect(sine, 0, i2s, 0);
	delay(1000);
	conn.disconnect();
	delay(500);
	conn.connect(sine, 0, i2s, 1);
	delay(500);
}

void test_all() {
	test_screen();
	test_leds();
	test_speakers();
}
