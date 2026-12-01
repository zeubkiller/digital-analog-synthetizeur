#pragma once

#if defined(ARDUINO_ARCH_ESP32)
#include <Arduino.h>
#define ANALOG_BASS_IRAM_ATTR IRAM_ATTR
#else
#define ANALOG_BASS_IRAM_ATTR
#endif

void ANALOG_BASS_IRAM_ATTR module_AnalogBass_Simulation();
float ANALOG_BASS_IRAM_ATTR analogBassSoftClip(float input);

#undef ANALOG_BASS_IRAM_ATTR
