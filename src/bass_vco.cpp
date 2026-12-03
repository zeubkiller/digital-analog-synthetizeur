#include "bass_vco.h"

#include "patch_cables.h"
#include "pins.h"

DRAM_ATTR static const float kInvSampleRate =
    1.0f / static_cast<float>(SAMPLE_RATE);

volatile float cable_Bass_VCO = 0.0f;
volatile float cable_Bass_Sub = -1.0f;
volatile float cable_Bass_OscMix = 0.0f;

static float vco_Cap = 0.0f;
static bool lastSqHigh = false;
static bool subState = false;

// A 74HC74 (rather than a CD4013) divides the edge train for the sub-oscillator.
void module_BassVCO_Step()
{
  const float bassFrequency = cable_Bass_Freq;
  const float pitchEnvelope = cable_Bass_PitchEnvelope;
  const uint8_t mode = cable_Bass_ModeSnapshot;

  const float pitchZap =
      bassFrequency * (1.0f + pitchEnvelope * pitchEnvelope * 0.015f);
  vco_Cap += pitchZap * kInvSampleRate;
  if (vco_Cap >= 1.0f)
    vco_Cap -= 1.0f;
  const float vcoSaw = (vco_Cap * 2.0f) - 1.0f;
  const float vcoSq = (vco_Cap < 0.5f) ? 1.0f : -1.0f;
  cable_Bass_VCO = vcoSaw;

  const bool sqHigh = (vcoSq > 0.0f);
  if (sqHigh && !lastSqHigh)
    subState = !subState;
  lastSqHigh = sqHigh;
  const float subOut = subState ? 1.0f : -1.0f;
  cable_Bass_Sub = subOut;

  const float bassMix =
      mode == BASS_MODE_ACID
          ? (vcoSaw * 0.60f) + (subOut * 0.40f)
          : (vcoSaw * 0.20f) + (subOut * 0.80f);
  cable_Bass_OscMix = bassMix;
}

#if defined(ANALOG_BASS_TESTING)
void bass_vco_reset_state_for_test()
{
  vco_Cap = 0.0f;
  lastSqHigh = false;
  subState = false;
  cable_Bass_VCO = 0.0f;
  cable_Bass_Sub = -1.0f;
  cable_Bass_OscMix = 0.0f;
}

bool bass_vco_sub_state_for_test()
{
  return subState;
}
#endif
