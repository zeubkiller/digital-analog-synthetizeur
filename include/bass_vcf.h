#pragma once

#include <Arduino.h>

void IRAM_ATTR module_BassVCF_Step();

#if defined(ANALOG_BASS_TESTING)
void bass_vcf_reset_state_for_test();
void bass_vcf_set_state_for_test(float cap1, float cap2);
#endif
