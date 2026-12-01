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
void sequencer_reset_state_for_test();
void control_inputs_reset_state_for_test();
void ui_display_reset_state_for_test();
void onAudioTimer();
extern volatile uint32_t audioPwmErrorCount;

void setUp() {
  NativeArduino::reset();
  audioPwmErrorCount = 0;
  analog_bass_reset_state_for_test();
  sequencer_reset_state_for_test();
  control_inputs_reset_state_for_test();
  ui_display_reset_state_for_test();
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
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.0044521f, cable_Bass_VCF);
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.00026712f, cable_Bass_Final);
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
  vcf_Cutoff = 0.88f;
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
  vcf_Cutoff = 0.02f;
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
void test_native_sequencer_gate_timeout();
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
  RUN_ISOLATED_TEST(test_sub_oscillator_toggles_only_on_rising_edges);
  RUN_ISOLATED_TEST(test_callback_timing_over_100000_iterations);
  RUN_ISOLATED_TEST(test_native_sequencer_paths);
  RUN_ISOLATED_TEST(test_native_sequencer_gate_timeout);
  RUN_ISOLATED_TEST(test_native_control_input_paths);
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
