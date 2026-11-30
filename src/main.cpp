#include "app/application.hpp"
// #include "test_hardware.hpp"

//***********************************
//  SandBox modular synthesizer
//  Nikhil Talwalkar 2026
//***********************************

void setup() { sndbx::app::init(); }

void loop() {
	// update();
	sndbx::app::loop();
	// // for (int i{}; i < 2; ++i)
	// test_screen();
	// for (int i{}; i < 4; ++i)
	// 	test_leds();
}