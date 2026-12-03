#pragma once

#include <Arduino.h>

void IRAM_ATTR module_BassVCA_Step();

static inline float IRAM_ATTR bassVcaSoftClipAtHeadroom(float input,
                                                         float headroom)
{
  float x = input;
  if (x > headroom)
    x = headroom;
  if (x < -headroom)
    x = -headroom;

  const float xSquared = x * x;
  return (1.5f * x) - (0.5f * x * xSquared);
}

#if defined(ANALOG_BASS_TESTING)
void bass_vca_reset_state_for_test();
#endif
