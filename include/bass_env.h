#pragma once

#include <Arduino.h>

void IRAM_ATTR module_BassEnv_Step();

#if defined(ANALOG_BASS_TESTING)
void bass_env_reset_state_for_test();
void bass_env_set_state_for_test(float envelope);
float bass_env_punch_state_for_test();
#endif
