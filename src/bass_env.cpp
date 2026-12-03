#include "bass_env.h"

#include "patch_cables.h"

DRAM_ATTR static const float kEnvelopeAttackCoefficient = 0.02f;
DRAM_ATTR static const float kPunchReleaseCoefficient = 0.9955f;
DRAM_ATTR static const float kOrganVcaReleaseCoefficient = 0.995f;

volatile float cable_Bass_Env = 0.0f;
volatile float cable_Bass_Punch = 0.0f;
volatile float cable_Bass_FilterEnvelope = 0.0f;
volatile float cable_Bass_PitchEnvelope = 0.0f;
volatile float cable_Bass_Headroom = 1.0f;
volatile uint8_t cable_Bass_ModeSnapshot = BASS_MODE_PUNCH;
volatile bool cable_Bass_AccentSnapshot = false;
volatile float env_Decay = 0.9992f;

static float env_Cap = 0.0f;
static float organVca_Cap = 0.0f;
static float punch_Cap = 0.0f;
static bool lastBassGate = false;

void module_BassEnv_Step()
{
  const bool bassGate = cable_Bass_Gate;
  const float decay = env_Decay;
  const uint8_t mode = bassMode;
  const float headroom = supplyHeadroom;
  const bool accent = cable_Bass_Accent;

  if (mode == BASS_MODE_PUNCH && bassGate && !lastBassGate)
    punch_Cap = 1.0f;
  else
    punch_Cap *= kPunchReleaseCoefficient;
  lastBassGate = bassGate;

  const float pitchEnvelope =
      mode == BASS_MODE_ORGAN ? 0.0f : env_Cap;
  cable_Bass_PitchEnvelope = pitchEnvelope;

  if (bassGate)
    env_Cap += (1.0f - env_Cap) * kEnvelopeAttackCoefficient;
  else
    env_Cap *= decay;

  if (bassGate)
    organVca_Cap += (1.0f - organVca_Cap) * kEnvelopeAttackCoefficient;
  else
    organVca_Cap *= kOrganVcaReleaseCoefficient;

  const float vcaEnvelope =
      mode == BASS_MODE_ORGAN ? organVca_Cap : env_Cap;
  cable_Bass_Env = vcaEnvelope;
  cable_Bass_FilterEnvelope = env_Cap;
  cable_Bass_Punch = punch_Cap;
  cable_Bass_Headroom = headroom;
  cable_Bass_ModeSnapshot = mode;
  cable_Bass_AccentSnapshot = accent;
}

#if defined(ANALOG_BASS_TESTING)
void bass_env_reset_state_for_test()
{
  env_Cap = 0.0f;
  organVca_Cap = 0.0f;
  punch_Cap = 0.0f;
  lastBassGate = false;
  cable_Bass_Env = 0.0f;
  cable_Bass_Punch = 0.0f;
  cable_Bass_FilterEnvelope = 0.0f;
  cable_Bass_PitchEnvelope = 0.0f;
  cable_Bass_Headroom = 1.0f;
  cable_Bass_ModeSnapshot = BASS_MODE_PUNCH;
  cable_Bass_AccentSnapshot = false;
}

void bass_env_set_state_for_test(float envelope)
{
  env_Cap = envelope;
  organVca_Cap = envelope;
}

float bass_env_punch_state_for_test()
{
  return punch_Cap;
}
#endif
