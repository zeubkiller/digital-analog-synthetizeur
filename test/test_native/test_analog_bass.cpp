#include <cstdint>
#include <cstdio>

#include <unity.h>

#include "native_timing.h"
#include "analog_bass.h"
#include "control_inputs.h"
#include "patch_cables.h"
#include "pins.h"
#include <Arduino.h>

void analog_bass_reset_state_for_test();
void analog_bass_set_filter_state_for_test(float cap1, float cap2,
                                           float envelope);
bool analog_bass_sub_state_for_test();
float analog_bass_punch_state_for_test();
void sequencer_reset_state_for_test();
void control_inputs_reset_state_for_test();
void ui_display_reset_state_for_test();
void scope_reset_state_for_test();
void onAudioTimer();
extern volatile uint32_t audioPwmErrorCount;

void setUp() {
  NativeArduino::reset();
  audioPwmErrorCount = 0;
  analog_bass_reset_state_for_test();
  sequencer_reset_state_for_test();
  control_inputs_reset_state_for_test();
  ui_display_reset_state_for_test();
  scope_reset_state_for_test();
  cable_Bass_Freq = 0.0f;
  cable_Bass_Gate = false;
  vcf_Cutoff = 0.2f;
  vcf_Reso = 0.5f;
  env_Decay = 0.9992f;
  vca_Drive = 2.0f;
}

void tearDown() {}

void test_nominal_first_sample() {
  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.25f;
  cable_Bass_Gate = true;

  module_AnalogBass_Simulation();

  TEST_ASSERT_FLOAT_WITHIN(0.00001f, -0.5f, cable_Bass_VCO);
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 1.0f, cable_Bass_Sub);
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.02f, cable_Bass_Env);
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.2148412f, cable_Bass_VCF);
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.0174014f, cable_Bass_Final);
}

void test_envelope_has_rc_attack_then_exponential_release() {
  cable_Bass_Gate = true;
  env_Decay = 0.5f;
  module_AnalogBass_Simulation();
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.02f, cable_Bass_Env);

  module_AnalogBass_Simulation();
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.0396f, cable_Bass_Env);

  cable_Bass_Gate = false;
  module_AnalogBass_Simulation();
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.0198f, cable_Bass_Env);
}

void test_soft_clipping_cubic_shape_and_clamps() {
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.6875f, analogBassSoftClip(0.5f));
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, -0.6875f, analogBassSoftClip(-0.5f));
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 1.0f, analogBassSoftClip(2.0f));
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, -1.0f, analogBassSoftClip(-2.0f));
}

void test_filter_cutoff_is_clamped_at_upper_bound() {
  cable_Bass_Gate = true;
  vcf_Cutoff = 2.0f;
  module_AnalogBass_Simulation();
  const float clampedOutput = cable_Bass_VCF;

  analog_bass_reset_state_for_test();
  cable_Bass_Gate = true;
  vcf_Cutoff = 0.75f;
  module_AnalogBass_Simulation();
  TEST_ASSERT_FLOAT_WITHIN(0.000001f, clampedOutput, cable_Bass_VCF);
}

void test_filter_cutoff_is_clamped_at_lower_bound() {
  cable_Bass_Gate = false;
  vcf_Cutoff = -1.0f;
  module_AnalogBass_Simulation();
  const float clampedOutput = cable_Bass_VCF;

  analog_bass_reset_state_for_test();
  cable_Bass_Gate = false;
  vcf_Cutoff = 0.01f;
  module_AnalogBass_Simulation();
  TEST_ASSERT_FLOAT_WITHIN(0.000001f, clampedOutput, cable_Bass_VCF);
}

void test_vca_soft_clips_at_both_polarities() {
  cable_Bass_Gate = true;
  cable_Bass_Freq = 0.0f;
  env_Decay = 1.0f;
  vcf_Reso = 0.0f;
  vca_Drive = 4.0f;
  analog_bass_set_filter_state_for_test(1.0f, 1.0f, 1.0f);
  module_AnalogBass_Simulation();
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f, cable_Bass_Final);

  analog_bass_reset_state_for_test();
  cable_Bass_Freq = 0.0f;
  cable_Bass_Gate = false;
  env_Decay = 1.0f;
  vcf_Cutoff = 0.02f;
  vcf_Reso = 0.0f;
  vca_Drive = 4.0f;
  analog_bass_set_filter_state_for_test(-1.0f, -1.0f, 1.0f);
  module_AnalogBass_Simulation();
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, -1.0f, cable_Bass_Final);
}

void test_pitch_envelope_modulation_stays_below_1_5_percent() {
  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.25f;
  cable_Bass_Gate = false;
  env_Decay = 1.0f;
  analog_bass_set_filter_state_for_test(0.0f, 0.0f, 1.0f);

  module_AnalogBass_Simulation();

  TEST_ASSERT_TRUE(cable_Bass_VCO >= -0.5f);
  TEST_ASSERT_TRUE(cable_Bass_VCO <= -0.4924f);
}

void test_kick_envelope_sidechains_bass_vca() {
  cable_Bass_Freq = 0.0f;
  cable_Bass_Gate = false;
  cable_Kick_Env = 0.0f;
  vcf_Cutoff = 0.2f;
  vcf_Reso = 0.0f;
  env_Decay = 1.0f;
  vca_Drive = 0.01f;
  analog_bass_set_filter_state_for_test(0.0f, 0.0f, 1.0f);
  module_AnalogBass_Simulation();
  const float bassWithoutKick = cable_Bass_Final;

  analog_bass_reset_state_for_test();
  cable_Bass_Freq = 0.0f;
  cable_Bass_Gate = false;
  cable_Kick_Env = 1.0f;
  vcf_Cutoff = 0.2f;
  vcf_Reso = 0.0f;
  env_Decay = 1.0f;
  vca_Drive = 0.01f;
  analog_bass_set_filter_state_for_test(0.0f, 0.0f, 1.0f);
  module_AnalogBass_Simulation();

  TEST_ASSERT_FLOAT_WITHIN(0.000001f, bassWithoutKick * 0.65f,
                           cable_Bass_Final);
}

void test_acid_mode_saw_mix_and_accent_open_filter() {
  analog_bass_reset_state_for_test();
  bassMode = BASS_MODE_PUNCH;
  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.25f;
  cable_Bass_Gate = false;
  cable_Bass_Accent = false;
  cable_Kick_Env = 0.0f;
  vcf_Cutoff = 0.1f;
  vcf_Reso = 0.0f;
  env_Decay = 1.0f;
  vca_Drive = 1.0f;
  module_AnalogBass_Simulation();
  const float punchFilterOutput = cable_Bass_VCF;

  analog_bass_reset_state_for_test();
  bassMode = BASS_MODE_ACID;
  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.25f;
  cable_Bass_Gate = false;
  cable_Bass_Accent = false;
  vcf_Cutoff = 0.1f;
  vcf_Reso = 0.0f;
  env_Decay = 1.0f;
  vca_Drive = 1.0f;
  module_AnalogBass_Simulation();
  const float acidFilterOutput = cable_Bass_VCF;
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, punchFilterOutput / 7.0f,
                           acidFilterOutput);

  analog_bass_reset_state_for_test();
  bassMode = BASS_MODE_ACID;
  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.25f;
  cable_Bass_Gate = true;
  cable_Bass_Accent = false;
  vcf_Cutoff = 0.1f;
  vcf_Reso = 0.0f;
  env_Decay = 1.0f;
  vca_Drive = 1.0f;
  module_AnalogBass_Simulation();
  const float acidEnvelopeOutput = cable_Bass_VCF;

  analog_bass_reset_state_for_test();
  bassMode = BASS_MODE_ACID;
  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.25f;
  cable_Bass_Gate = true;
  cable_Bass_Accent = true;
  vcf_Cutoff = 0.1f;
  vcf_Reso = 0.0f;
  env_Decay = 1.0f;
  vca_Drive = 1.0f;
  module_AnalogBass_Simulation();
  TEST_ASSERT_TRUE(cable_Bass_VCF > acidEnvelopeOutput);
}

void test_organ_vca_release_is_independent_of_decay() {
  analog_bass_reset_state_for_test();
  bassMode = BASS_MODE_ORGAN;
  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.25f;
  cable_Bass_Gate = false;
  cable_Bass_Accent = false;
  vcf_Cutoff = 0.1f;
  vcf_Reso = 0.0f;
  env_Decay = 0.5f;
  vca_Drive = 1.0f;
  analog_bass_set_filter_state_for_test(0.0f, 0.0f, 1.0f);
  module_AnalogBass_Simulation();
  const float fastDecayFilterOutput = cable_Bass_VCF;
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.995f, cable_Bass_Env);

  analog_bass_reset_state_for_test();
  bassMode = BASS_MODE_ORGAN;
  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.25f;
  cable_Bass_Gate = false;
  cable_Bass_Accent = false;
  vcf_Cutoff = 0.1f;
  vcf_Reso = 0.0f;
  env_Decay = 0.9f;
  vca_Drive = 1.0f;
  analog_bass_set_filter_state_for_test(0.0f, 0.0f, 1.0f);
  module_AnalogBass_Simulation();
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.995f, cable_Bass_Env);
  TEST_ASSERT_TRUE(cable_Bass_VCF > fastDecayFilterOutput);

  cable_Bass_Gate = true;
  analog_bass_reset_state_for_test();
  bassMode = BASS_MODE_ORGAN;
  cable_Bass_Freq = 0.0f;
  cable_Bass_Gate = true;
  vcf_Cutoff = 0.1f;
  vcf_Reso = 0.0f;
  env_Decay = 0.5f;
  analog_bass_set_filter_state_for_test(0.0f, 0.0f, 0.0f);
  module_AnalogBass_Simulation();
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.02f, cable_Bass_Env);
  cable_Bass_Gate = false;
  module_AnalogBass_Simulation();
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.0199f, cable_Bass_Env);
}

void test_punch_envelope_has_20ms_rc_release() {
  cable_Bass_Freq = 0.0f;
  cable_Bass_Gate = true;
  module_AnalogBass_Simulation();
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 1.0f,
                           analog_bass_punch_state_for_test());

  cable_Bass_Gate = false;
  for (int i = 0; i < 220; ++i)
    module_AnalogBass_Simulation();
  TEST_ASSERT_FLOAT_WITHIN(0.02f, 0.37f,
                           analog_bass_punch_state_for_test());
}

void test_low_battery_reduces_vcf_and_vca_headroom() {
  vcf_Cutoff = 0.02f;
  vcf_Reso = 0.75f;
  env_Decay = 1.0f;
  vca_Drive = 1.0f;
  cable_Bass_Freq = 0.0f;
  cable_Bass_Gate = false;

  analog_bass_set_filter_state_for_test(1.0f, -1.0f, 1.0f);
  module_AnalogBass_Simulation();
  const float nominalVcf = cable_Bass_VCF;

  analog_bass_reset_state_for_test();
  supplyHeadroom = 0.85f;
  vcf_Cutoff = 0.02f;
  vcf_Reso = 0.75f;
  env_Decay = 1.0f;
  vca_Drive = 1.0f;
  cable_Bass_Freq = 0.0f;
  cable_Bass_Gate = false;
  analog_bass_set_filter_state_for_test(1.0f, -1.0f, 1.0f);
  module_AnalogBass_Simulation();
  TEST_ASSERT_TRUE(cable_Bass_VCF < nominalVcf);

  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.9679375f,
                           analogBassSoftClip(2.0f));

  analog_bass_reset_state_for_test();
  supplyHeadroom = 0.85f;
  vcf_Cutoff = 0.02f;
  vcf_Reso = 0.0f;
  env_Decay = 1.0f;
  vca_Drive = 4.0f;
  cable_Bass_Freq = 0.0f;
  cable_Bass_Gate = true;
  analog_bass_set_filter_state_for_test(1.0f, 1.0f, 1.0f);
  module_AnalogBass_Simulation();
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.9679375f, cable_Bass_Final);
}

void test_sub_oscillator_toggles_only_on_rising_edges() {
  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.75f;
  module_AnalogBass_Simulation();
  TEST_ASSERT_FALSE(analog_bass_sub_state_for_test());

  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.25f;
  module_AnalogBass_Simulation();
  TEST_ASSERT_TRUE(analog_bass_sub_state_for_test());

  cable_Bass_Freq = 0.0f;
  module_AnalogBass_Simulation();
  TEST_ASSERT_TRUE(analog_bass_sub_state_for_test());

  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.75f;
  module_AnalogBass_Simulation();
  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.25f;
  module_AnalogBass_Simulation();
  TEST_ASSERT_FALSE(analog_bass_sub_state_for_test());
}

void test_callback_timing_over_100000_iterations() {
  constexpr std::uint32_t kIterations = 100000;
  constexpr std::uint64_t kMaxNativeCallbackNs = 2268;

  analog_bass_reset_state_for_test();
  cable_Bass_Freq = 440.0f;
  cable_Bass_Gate = true;

  const NativeTiming::Results timing =
      NativeTiming::measure(module_AnalogBass_Simulation, kIterations);
  std::printf("analog_bass callback: avg=%llu ns, p99.9=%llu ns, "
              "max estimate=%llu ns, raw peak=%llu ns, timing outliers=%u/%u\n",
              static_cast<unsigned long long>(timing.averageCallbackNs),
              static_cast<unsigned long long>(timing.percentile99_9CallbackNs),
              static_cast<unsigned long long>(timing.worstCallbackNs),
              static_cast<unsigned long long>(timing.rawWorstNs),
              timing.schedulerOutliers, kIterations);

  TEST_ASSERT_LESS_THAN(kMaxNativeCallbackNs, timing.averageCallbackNs);
  TEST_ASSERT_LESS_THAN(kMaxNativeCallbackNs, timing.percentile99_9CallbackNs);
  TEST_ASSERT_LESS_THAN(kIterations / 10, timing.schedulerOutliers);
}

void test_native_sequencer_paths();
void test_native_sequencer_invalid_pattern();
void test_native_sequencer_proportional_gate();
void test_native_sequencer_linear_pitch_cv();
void test_native_kick_envelope_export_and_melody_level();
void test_native_scope_trigger_and_capture_state_machine();
void test_native_scope_silence_does_not_trigger();
void test_native_groove_accent_and_slide();
void test_native_button_short_and_long_actions();
void test_native_control_cutoff_curve_and_tempo_range();
void test_native_control_input_paths();
void test_native_audio_timer_paths();
void test_native_worst_case_timer_load();
void test_native_setup_failure_paths();
void test_native_main_loop_integration();
void test_native_pwm_error_reporting();
void test_native_ui_render_and_refresh();
void test_native_ui_invalid_state_and_missing_display();

int main() {
  UNITY_BEGIN();
#define RUN_ISOLATED_TEST(testFunction) \
  do {                                 \
    setUp();                           \
    RUN_TEST(testFunction);            \
    tearDown();                        \
  } while (0)
  RUN_ISOLATED_TEST(test_nominal_first_sample);
  RUN_ISOLATED_TEST(test_envelope_has_rc_attack_then_exponential_release);
  RUN_ISOLATED_TEST(test_soft_clipping_cubic_shape_and_clamps);
  RUN_ISOLATED_TEST(test_filter_cutoff_is_clamped_at_upper_bound);
  RUN_ISOLATED_TEST(test_filter_cutoff_is_clamped_at_lower_bound);
  RUN_ISOLATED_TEST(test_vca_soft_clips_at_both_polarities);
  RUN_ISOLATED_TEST(test_pitch_envelope_modulation_stays_below_1_5_percent);
  RUN_ISOLATED_TEST(test_kick_envelope_sidechains_bass_vca);
  RUN_ISOLATED_TEST(test_acid_mode_saw_mix_and_accent_open_filter);
  RUN_ISOLATED_TEST(test_organ_vca_release_is_independent_of_decay);
  RUN_ISOLATED_TEST(test_punch_envelope_has_20ms_rc_release);
  RUN_ISOLATED_TEST(test_low_battery_reduces_vcf_and_vca_headroom);
  RUN_ISOLATED_TEST(test_sub_oscillator_toggles_only_on_rising_edges);
  RUN_ISOLATED_TEST(test_callback_timing_over_100000_iterations);
  RUN_ISOLATED_TEST(test_native_sequencer_paths);
  RUN_ISOLATED_TEST(test_native_sequencer_invalid_pattern);
  RUN_ISOLATED_TEST(test_native_sequencer_proportional_gate);
  RUN_ISOLATED_TEST(test_native_sequencer_linear_pitch_cv);
  RUN_ISOLATED_TEST(test_native_kick_envelope_export_and_melody_level);
  RUN_ISOLATED_TEST(test_native_scope_trigger_and_capture_state_machine);
  RUN_ISOLATED_TEST(test_native_scope_silence_does_not_trigger);
  RUN_ISOLATED_TEST(test_native_groove_accent_and_slide);
  RUN_ISOLATED_TEST(test_native_control_cutoff_curve_and_tempo_range);
  RUN_ISOLATED_TEST(test_native_control_input_paths);
  RUN_ISOLATED_TEST(test_native_button_short_and_long_actions);
  RUN_ISOLATED_TEST(test_native_audio_timer_paths);
  RUN_ISOLATED_TEST(test_native_worst_case_timer_load);
  RUN_ISOLATED_TEST(test_native_setup_failure_paths);
  RUN_ISOLATED_TEST(test_native_main_loop_integration);
  RUN_ISOLATED_TEST(test_native_pwm_error_reporting);
  RUN_ISOLATED_TEST(test_native_ui_render_and_refresh);
  RUN_ISOLATED_TEST(test_native_ui_invalid_state_and_missing_display);
#undef RUN_ISOLATED_TEST
  return UNITY_END();
}
