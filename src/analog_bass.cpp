#include "analog_bass.h"
#include "pins.h"
#include "patch_cables.h"

DRAM_ATTR static const float kInvSampleRate =
    1.0f / static_cast<float>(SAMPLE_RATE);
DRAM_ATTR static const float kEnvelopeAttackCoefficient = 0.02f;
DRAM_ATTR static const float kPunchReleaseCoefficient = 0.9955f;
DRAM_ATTR static const float kOrganVcaReleaseCoefficient = 0.995f;

// Analogue equivalent: regulated 3.3-4.5 V AA supply (3 alkaline cells fall
// from about 4.5 V toward 3.6 V; regulate a 4-cell pack). Bias audio at Vbat/2.
// MCP6002 is rail-to-rail; LM358 is a low-voltage alternative with less swing.
// Use 1N4148 clamps and a 74HC74 for the sub-oscillator (not a CD4013).
volatile float cable_Bass_VCO = 0.0f;
volatile float cable_Bass_Sub = -1.0f;
volatile float cable_Bass_Env = 0.0f;
volatile float cable_Bass_VCF = 0.0f;
volatile float cable_Bass_Final = 0.0f;
volatile float vcf_Cutoff = 0.2f;
volatile float vcf_Reso = 0.5f;
volatile float env_Decay = 0.9992f;
volatile float vca_Drive = 2.0f;
volatile float vca_Makeup = 1.0f;
volatile float supplyHeadroom = 1.0f;

static float vco_Cap = 0.0f;
static bool lastSqHigh = false, subState = false;
static float env_Cap = 0.0f, organVca_Cap = 0.0f, punch_Cap = 0.0f;
static bool lastBassGate = false;
static float vcf_Cap1 = 0.0f, vcf_Cap2 = 0.0f;

static float IRAM_ATTR analogBassSoftClipAtHeadroom(float input, float headroom)
{
  float x = input;
  if (x > headroom)
    x = headroom;
  if (x < -headroom)
    x = -headroom;

  const float xSquared = x * x;
  return (1.5f * x) - (0.5f * x * xSquared);
}

float analogBassSoftClip(float input)
{
  const float headroom = supplyHeadroom;
  return analogBassSoftClipAtHeadroom(input, headroom);
}

void module_AnalogBass_Simulation()
{
  const float bassFrequency = cable_Bass_Freq;
  const bool bassGate = cable_Bass_Gate;
  const float cutoff = vcf_Cutoff;
  const float resonance = vcf_Reso;
  const float decay = env_Decay;
  const float drive = vca_Drive;
  const float makeup = vca_Makeup;
  const float headroom = supplyHeadroom;
  const float kickEnv = cable_Kick_Env;
  const uint8_t mode = bassMode;
  const bool accent = cable_Bass_Accent;

  // A gate-edge RC differentiator charges the short PUNCH envelope.
  if (mode == BASS_MODE_PUNCH && bassGate && !lastBassGate)
    punch_Cap = 1.0f;
  else
    punch_Cap *= kPunchReleaseCoefficient;
  lastBassGate = bassGate;

  const float pitchEnvelope = mode == BASS_MODE_ORGAN ? 0.0f : env_Cap;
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

  const float envelopeAmount = mode == BASS_MODE_ACID ? 0.55f : 0.20f;
  const float effectiveCutoff = cutoff + (accent ? 0.08f : 0.0f);
  const float punchOpening =
      mode == BASS_MODE_PUNCH ? punch_Cap * 0.35f : 0.0f;
  // Two-pole Sallen-Key-style low-pass; Accent switches in extra cutoff.
  float totalCut =
      effectiveCutoff + (env_Cap * envelopeAmount) + punchOpening;
  if (totalCut > 0.75f)
    totalCut = 0.75f;
  if (totalCut < 0.01f)
    totalCut = 0.01f;

  // Battery sag lowers the VCF feedback and VCA output clipping thresholds.
  const float feedback =
      (resonance * 3.6f) *
      analogBassSoftClipAtHeadroom(vcf_Cap1 - vcf_Cap2, headroom);
  vcf_Cap1 += totalCut * (bassMix - vcf_Cap1 + feedback);
  vcf_Cap2 += totalCut * (vcf_Cap1 - vcf_Cap2);

  const float filterOutput = vcf_Cap2;
  cable_Bass_VCF = filterOutput;
  // Drive models the diode-loaded VCA; makeup restores level after clipping.
  const float attackGain =
      mode == BASS_MODE_PUNCH ? 1.0f + (punch_Cap * 0.35f) : 1.0f;
  const float effectiveDrive = drive * (accent ? 1.15f : 1.0f);
  float drivenAmp = filterOutput * vcaEnvelope * effectiveDrive * attackGain;
  // A diode/resistor sidechain pulls the VCA control voltage down on each kick.
  drivenAmp *= 1.0f - (kickEnv * 0.35f);
  cable_Bass_Final =
      analogBassSoftClipAtHeadroom(drivenAmp, headroom) * makeup;
}

#if defined(ANALOG_BASS_TESTING)
void analog_bass_reset_state_for_test()
{
  vco_Cap = 0.0f;
  lastSqHigh = false;
  subState = false;
  env_Cap = 0.0f;
  organVca_Cap = 0.0f;
  punch_Cap = 0.0f;
  lastBassGate = false;
  vcf_Cap1 = 0.0f;
  vcf_Cap2 = 0.0f;
  cable_Bass_VCO = 0.0f;
  cable_Bass_Sub = -1.0f;
  cable_Bass_Env = 0.0f;
  cable_Bass_VCF = 0.0f;
  cable_Bass_Final = 0.0f;
  vca_Makeup = 1.0f;
  supplyHeadroom = 1.0f;
}

void analog_bass_set_filter_state_for_test(float cap1, float cap2,
                                           float envelope)
{
  vcf_Cap1 = cap1;
  vcf_Cap2 = cap2;
  env_Cap = envelope;
  organVca_Cap = envelope;
}

bool analog_bass_sub_state_for_test()
{
  return subState;
}

float analog_bass_punch_state_for_test()
{
  return punch_Cap;
}
#endif
