#pragma once

#include <Arduino.h>

void IRAM_ATTR module_BassVCO_Step();

#if defined(ANALOG_BASS_TESTING)
void bass_vco_reset_state_for_test();
bool bass_vco_sub_state_for_test();
#endif
