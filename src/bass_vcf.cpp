#include "bass_vcf.h"

#include "bass_vca.h"
#include "patch_cables.h"

// Battery sag lowers the VCF feedback and VCA output clipping thresholds.
// Hardware equivalent: bias the Sallen-Key stages at Vbat/2; use a regulated
// 3.3-4.5 V rail, an MCP6002 rail-to-rail op-amp, or an LM358 with less swing.
// Three alkaline cells fall from about 4.5 V toward 3.6 V; regulate a 4-cell
// pack.
volatile float cable_Bass_VCF = 0.0f;
volatile float vcf_Cutoff = 0.2f;
volatile float vcf_Reso = 0.5f;

static float vcf_Cap1 = 0.0f;
static float vcf_Cap2 = 0.0f;

// The two state variables model a two-pole Sallen-Key-style low-pass.
void module_BassVCF_Step()
{
  const float cutoff = vcf_Cutoff;
  const float resonance = vcf_Reso;
  const float filterEnvelope = cable_Bass_FilterEnvelope;
  const float punch = cable_Bass_Punch;
  const float headroom = cable_Bass_Headroom;
  const uint8_t mode = cable_Bass_ModeSnapshot;
  const bool accent = cable_Bass_AccentSnapshot;
  const float bassMix = cable_Bass_OscMix;

  const float envelopeAmount = mode == BASS_MODE_ACID ? 0.32f : 0.20f;
  const float effectiveCutoff = cutoff + (accent ? 0.08f : 0.0f);
  const float punchOpening =
      mode == BASS_MODE_PUNCH ? punch * 0.35f : 0.0f;
  float totalCut =
      effectiveCutoff + (filterEnvelope * envelopeAmount) + punchOpening;
  if (totalCut > 0.85f)
    totalCut = 0.85f;
  if (totalCut < 0.01f)
    totalCut = 0.01f;

  const float feedback =
      (resonance * 3.2f) *
      bassVcaSoftClipAtHeadroom(vcf_Cap1 - vcf_Cap2, headroom);
  vcf_Cap1 += totalCut * (bassMix - vcf_Cap1 + feedback);
  vcf_Cap2 += totalCut * (vcf_Cap1 - vcf_Cap2);

  cable_Bass_VCF = vcf_Cap2;
}

#if defined(ANALOG_BASS_TESTING)
void bass_vcf_reset_state_for_test()
{
  vcf_Cap1 = 0.0f;
  vcf_Cap2 = 0.0f;
  cable_Bass_VCF = 0.0f;
}

void bass_vcf_set_state_for_test(float cap1, float cap2)
{
  vcf_Cap1 = cap1;
  vcf_Cap2 = cap2;
}
#endif
