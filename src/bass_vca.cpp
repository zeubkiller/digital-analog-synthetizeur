#include "bass_vca.h"

#include "analog_bass.h"
#include "patch_cables.h"

volatile float cable_Bass_Final = 0.0f;
volatile float vca_Drive = 2.0f;
volatile float vca_Makeup = 1.0f;
volatile float supplyHeadroom = 1.0f;

// 1N4148 diode/resistor loading provides the analogue equivalent of this clip.
float analogBassSoftClip(float input)
{
  const float headroom = supplyHeadroom;
  return bassVcaSoftClipAtHeadroom(input, headroom);
}

void module_BassVCA_Step()
{
  const float filterOutput = cable_Bass_VCF;
  const float vcaEnvelope = cable_Bass_Env;
  const float punch = cable_Bass_Punch;
  const float kickEnv = cable_Kick_Env;
  const float drive = vca_Drive;
  const float makeup = vca_Makeup;
  const float headroom = cable_Bass_Headroom;
  const uint8_t mode = cable_Bass_ModeSnapshot;
  const bool accent = cable_Bass_AccentSnapshot;

  const float attackGain =
      mode == BASS_MODE_PUNCH ? 1.0f + (punch * 0.35f) : 1.0f;
  const float effectiveDrive = drive * (accent ? 1.15f : 1.0f);
  float drivenAmp =
      filterOutput * vcaEnvelope * effectiveDrive * attackGain;
  drivenAmp *= 1.0f - (kickEnv * 0.35f);
  cable_Bass_Final =
      bassVcaSoftClipAtHeadroom(drivenAmp, headroom) * makeup;
}
