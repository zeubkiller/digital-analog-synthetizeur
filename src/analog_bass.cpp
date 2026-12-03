#include "analog_bass.h"
#include "bass_env.h"
#include "bass_vca.h"
#include "bass_vcf.h"
#include "bass_vco.h"
#include "patch_cables.h"

void module_AnalogBass_Simulation()
{
  module_BassEnv_Step();
  module_BassVCO_Step();
  module_BassVCF_Step();
  module_BassVCA_Step();
}

#if defined(ANALOG_BASS_TESTING)
void analog_bass_reset_state_for_test()
{
  bass_vco_reset_state_for_test();
  bass_env_reset_state_for_test();
  bass_vcf_reset_state_for_test();
  cable_Bass_Final = 0.0f;
  vca_Makeup = 1.0f;
  supplyHeadroom = 1.0f;
}

void analog_bass_set_filter_state_for_test(float cap1, float cap2,
                                           float envelope)
{
  bass_vcf_set_state_for_test(cap1, cap2);
  bass_env_set_state_for_test(envelope);
}

bool analog_bass_sub_state_for_test()
{
  return bass_vco_sub_state_for_test();
}

float analog_bass_punch_state_for_test()
{
  return bass_env_punch_state_for_test();
}
#endif
