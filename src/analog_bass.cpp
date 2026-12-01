#include "analog_bass.h"
#include "pins.h"
#include "patch_cables.h"

DRAM_ATTR static const float kInvSampleRate =
    1.0f / static_cast<float>(SAMPLE_RATE);
DRAM_ATTR static const float kEnvelopeAttackCoefficient = 0.02f;

volatile float cable_Bass_VCO = 0.0f;
volatile float cable_Bass_Sub = -1.0f;
volatile float cable_Bass_Env = 0.0f;
volatile float cable_Bass_VCF = 0.0f;
volatile float cable_Bass_Final = 0.0f;
volatile float vcf_Cutoff = 0.2f;
volatile float vcf_Reso = 0.5f;
volatile float env_Decay = 0.9992f;
volatile float vca_Drive = 2.0f;

static float vco_Cap = 0.0f;
static bool lastSqHigh = false, subState = false;
static float env_Cap = 0.0f;
static float vcf_Cap1 = 0.0f, vcf_Cap2 = 0.0f;

float analogBassSoftClip(float input)
{
  float x = input;
  if (x > 1.0f)
    x = 1.0f;
  if (x < -1.0f)
    x = -1.0f;

  const float xSquared = x * x;
  return (1.5f * x) - (0.5f * x * xSquared);
}

void module_AnalogBass_Simulation()
{
  const float bassFrequency = cable_Bass_Freq;
  const bool bassGate = cable_Bass_Gate;
  const float cutoff = vcf_Cutoff;
  const float resonance = vcf_Reso;
  const float decay = env_Decay;
  const float drive = vca_Drive;

  float pitchZap = bassFrequency * (1.0f + env_Cap * env_Cap * 0.35f);
  vco_Cap += pitchZap * kInvSampleRate;
  if (vco_Cap >= 1.0f) vco_Cap -= 1.0f;
  const float vcoSaw = (vco_Cap * 2.0f) - 1.0f;
  const float vcoSq = (vco_Cap < 0.5f) ? 1.0f : -1.0f;
  cable_Bass_VCO = vcoSaw;

  const bool sqHigh = (vcoSq > 0.0f);
  if (sqHigh && !lastSqHigh) subState = !subState;
  lastSqHigh = sqHigh;
  const float subOut = subState ? 1.0f : -1.0f;
  cable_Bass_Sub = subOut;

  const float bassMix = (vcoSaw * 0.60f) + (subOut * 0.40f);

  if (bassGate)
    env_Cap += (1.0f - env_Cap) * kEnvelopeAttackCoefficient;
  else
    env_Cap *= decay;
  cable_Bass_Env = env_Cap;

  float totalCut = cutoff + (env_Cap * 0.55f);
  if (totalCut > 0.88f) totalCut = 0.88f;
  if (totalCut < 0.02f) totalCut = 0.02f;

  const float feedback = (resonance * 3.6f) *
                         analogBassSoftClip(vcf_Cap1 - vcf_Cap2);
  vcf_Cap1 += totalCut * (bassMix - vcf_Cap1 + feedback);
  vcf_Cap2 += totalCut * (vcf_Cap1 - vcf_Cap2);

  const float filterOutput = vcf_Cap2;
  cable_Bass_VCF = filterOutput;
  const float amp = filterOutput * env_Cap * drive;
  cable_Bass_Final = analogBassSoftClip(amp);
}

#if defined(ANALOG_BASS_TESTING)
void analog_bass_reset_state_for_test() {
  vco_Cap = 0.0f;
  lastSqHigh = false;
  subState = false;
  env_Cap = 0.0f;
  vcf_Cap1 = 0.0f;
  vcf_Cap2 = 0.0f;
  cable_Bass_VCO = 0.0f;
  cable_Bass_Sub = -1.0f;
  cable_Bass_Env = 0.0f;
  cable_Bass_VCF = 0.0f;
  cable_Bass_Final = 0.0f;
}

void analog_bass_set_filter_state_for_test(float cap1, float cap2,
                                           float envelope) {
  vcf_Cap1 = cap1;
  vcf_Cap2 = cap2;
  env_Cap = envelope;
}

bool analog_bass_sub_state_for_test() {
  return subState;
}
#endif
