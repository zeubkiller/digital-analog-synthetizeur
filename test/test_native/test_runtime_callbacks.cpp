#include <cstdint>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <unity.h>

#include <Arduino.h>
#include <Adafruit_SSD1306.h>
#include <driver/ledc.h>

#include "analog_bass.h"
#include "audio_output.h"
#include "control_inputs.h"
#include "native_timing.h"
#include "patch_cables.h"
#include "pins.h"
#include "sequencer.h"
#include "ui_display.h"

extern volatile uint32_t debugPwmOut;
extern volatile uint32_t audioPwmErrorCount;

void sequencer_reset_state_for_test();
void sequencer_force_backing_state_for_test(float kickPhase, float kickEnv,
                                            float melodyPhase, float melodyEnv);
void sequencer_set_clock_counter_for_test(unsigned long counter);
void analog_bass_reset_state_for_test();
void control_inputs_reset_state_for_test();
void ui_display_reset_state_for_test();
void scope_reset_state_for_test();
void scope_capture_sample_for_test(float sample, float envelope);
unsigned int ui_display_init_calls_for_test();
unsigned int ui_display_update_calls_for_test();
void onAudioTimer();
void setup();
void loop();
namespace {
void setAnalogBaseline(int value) {
  for (uint8_t pin = POT_DRIVE; pin <= POT_TEMPO; ++pin) {
    NativeArduino::analogValues[pin] = value;
  }
  NativeArduino::digitalValues[BTN_PATTERN] = HIGH;
  NativeArduino::digitalValues[BTN_BACKING] = HIGH;
}

void resetRuntimeState() {
  NativeArduino::reset();
  sequencer_reset_state_for_test();
  control_inputs_reset_state_for_test();
  setAnalogBaseline(0);
  initControlInputs();
}

void feedScopeSample(float sample, float envelope) {
  scope_capture_sample_for_test(sample, envelope);
  scope_capture_sample_for_test(sample, envelope);
}
}

void test_native_sequencer_paths() {
  backingEnabled = false;
  samplesPerStep = 2;
  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_EQUAL_INT(0, currentStep);
  TEST_ASSERT_FALSE(cable_Bass_Gate);

  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_EQUAL_INT(1, currentStep);

  samplesPerStep = 1;
  currentStep = 2;
  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_TRUE(cable_Bass_Gate);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 65.41f, cable_Bass_Freq);
  const float expectedPitchCv =
      (65.41f - 49.00f) * (1.0f / (98.00f - 49.00f));
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, expectedPitchCv, cable_Bass_PitchCV);
  TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, cable_Backing_Out);
  TEST_ASSERT_EQUAL_INT(3, currentStep);

  currentPattern = 2;
  currentStep = 15;
  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_EQUAL_INT(0, currentStep);
  TEST_ASSERT_TRUE(cable_Bass_Gate);

  sequencer_reset_state_for_test();
  backingEnabled = false;
  samplesPerStep = ULONG_MAX;
  currentStep = 0;
  sequencer_set_clock_counter_for_test(ULONG_MAX - 1);
  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_EQUAL_INT(1, currentStep);
  TEST_ASSERT_FALSE(cable_Bass_Gate);

  sequencer_reset_state_for_test();
  backingEnabled = false;
  samplesPerStep = 1;
  currentStep = 1;
  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, cable_Backing_Out);

  sequencer_reset_state_for_test();
  backingEnabled = true;
  samplesPerStep = 1;
  currentStep = 1;
  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, cable_Backing_Out);

  sequencer_reset_state_for_test();
  backingEnabled = true;
  samplesPerStep = 1;
  currentStep = 0;
  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_TRUE(cable_Backing_Out != 0.0f);

  samplesPerStep = ULONG_MAX;
  for (int i = 0; i < 10000; ++i) {
    module_ESP32_SequencerAndBacking();
  }
  TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, cable_Backing_Out);
}

void test_native_sequencer_invalid_pattern() {
  constexpr int invalidPatterns[] = {-1, 3};

  for (const int pattern : invalidPatterns) {
    sequencer_reset_state_for_test();
    backingEnabled = false;
    samplesPerStep = 1;
    currentPattern = pattern;
    currentStep = 2;
    cable_Bass_Freq = 123.0f;
    cable_Bass_PitchCV = 0.5f;
    cable_Bass_Gate = true;

    module_ESP32_SequencerAndBacking();

    TEST_ASSERT_FALSE(cable_Bass_Gate);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 123.0f, cable_Bass_Freq);
    TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.5f, cable_Bass_PitchCV);
  }
}

void test_native_sequencer_proportional_gate() {
  sequencer_reset_state_for_test();
  backingEnabled = false;
  samplesPerStep = 1000;
  currentStep = 2;
  sequencer_set_clock_counter_for_test(999);
  module_ESP32_SequencerAndBacking();

  for (int i = 0; i < 499; ++i) {
    module_ESP32_SequencerAndBacking();
  }
  TEST_ASSERT_TRUE(cable_Bass_Gate);

  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_FALSE(cable_Bass_Gate);

  sequencer_reset_state_for_test();
  backingEnabled = false;
  samplesPerStep = 2000;
  currentStep = 2;
  sequencer_set_clock_counter_for_test(1999);
  module_ESP32_SequencerAndBacking();

  for (int i = 0; i < 999; ++i) {
    module_ESP32_SequencerAndBacking();
  }
  TEST_ASSERT_TRUE(cable_Bass_Gate);

  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_FALSE(cable_Bass_Gate);
}

void test_native_sequencer_linear_pitch_cv() {
  sequencer_reset_state_for_test();
  backingEnabled = false;
  samplesPerStep = 1;
  currentStep = 6;

  module_ESP32_SequencerAndBacking();

  TEST_ASSERT_FLOAT_WITHIN(0.001f, 82.41f, cable_Bass_Freq);
  const float expectedPitchCv =
      (82.41f - 49.00f) * (1.0f / (98.00f - 49.00f));
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, expectedPitchCv, cable_Bass_PitchCV);

  sequencer_reset_state_for_test();
  backingEnabled = false;
  samplesPerStep = 1;
  currentPattern = 1;
  currentStep = 0;
  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 49.00f, cable_Bass_Freq);
  TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, cable_Bass_PitchCV);

  sequencer_reset_state_for_test();
  backingEnabled = false;
  samplesPerStep = 1;
  currentPattern = 0;
  currentStep = 14;
  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 98.00f, cable_Bass_Freq);
  TEST_ASSERT_FLOAT_WITHIN(0.0f, 1.0f, cable_Bass_PitchCV);
}

void test_native_groove_accent_and_slide() {
  sequencer_reset_state_for_test();
  backingEnabled = false;
  grooveEnabled = true;
  samplesPerStep = 100;
  currentStep = 14;
  sequencer_set_clock_counter_for_test(99);

  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 98.0f, cable_Bass_Freq);
  TEST_ASSERT_TRUE(cable_Bass_Accent);
  TEST_ASSERT_FALSE(cable_Bass_Slide);

  for (int index = 0; index < 100; ++index)
    module_ESP32_SequencerAndBacking();
  TEST_ASSERT_TRUE(cable_Bass_Slide);
  TEST_ASSERT_FALSE(cable_Bass_Accent);
  TEST_ASSERT_TRUE(cable_Bass_Freq < 98.0f);
  TEST_ASSERT_TRUE(cable_Bass_Freq > 82.41f);

  const float frequencyBeforeFurtherSlide = cable_Bass_Freq;
  for (int index = 0; index < 10; ++index)
    module_ESP32_SequencerAndBacking();
  TEST_ASSERT_TRUE(cable_Bass_Freq < frequencyBeforeFurtherSlide);

  grooveEnabled = false;
  const float frequencyWhenDisabled = cable_Bass_Freq;
  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_FALSE(cable_Bass_Slide);
  TEST_ASSERT_FALSE(cable_Bass_Accent);
  TEST_ASSERT_FLOAT_WITHIN(0.0f, frequencyWhenDisabled, cable_Bass_Freq);
}

void test_native_kick_envelope_export_and_melody_level() {
  sequencer_reset_state_for_test();
  backingEnabled = true;
  samplesPerStep = 1;
  currentStep = 0;
  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.9993f, cable_Kick_Env);

  sequencer_reset_state_for_test();
  backingEnabled = true;
  samplesPerStep = 1;
  currentStep = 2;
  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.0f, cable_Kick_Env);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.32f * 0.9994f, cable_Backing_Out);

  backingEnabled = false;
  samplesPerStep = ULONG_MAX;
  sequencer_force_backing_state_for_test(0.1f, 1.0f, 0.1f, 1.0f);
  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.0f, cable_Kick_Env);
}

void test_native_scope_trigger_and_capture_state_machine() {
  scope_reset_state_for_test();
  feedScopeSample(-0.1f, 0.1f);
  feedScopeSample(0.1f, 0.04f);
  TEST_ASSERT_EQUAL_INT(
      static_cast<int>(ScopeCaptureState::WAITING_TRIGGER),
      static_cast<int>(scopeCaptureState));

  feedScopeSample(-0.1f, 0.1f);
  feedScopeSample(0.1f, 0.16f);
  TEST_ASSERT_EQUAL_INT(
      static_cast<int>(ScopeCaptureState::CAPTURING),
      static_cast<int>(scopeCaptureState));
  TEST_ASSERT_EQUAL_INT(12, scopeCapture[0]);

  for (int index = 0; index < 127; ++index)
    feedScopeSample(index % 2 == 0 ? -0.5f : 0.5f, 0.2f);
  TEST_ASSERT_EQUAL_INT(
      static_cast<int>(ScopeCaptureState::READY),
      static_cast<int>(scopeCaptureState));
  TEST_ASSERT_TRUE(scopeFrameReady);
  TEST_ASSERT_EQUAL_INT(-63, scopeCapture[127]);

  feedScopeSample(-0.4f, 0.2f);
  TEST_ASSERT_EQUAL_INT(12, scopeCapture[0]);
  TEST_ASSERT_TRUE(scopeFrameReady);
}

void test_native_scope_silence_does_not_trigger() {
  scope_reset_state_for_test();
  for (int index = 0; index < 1000; ++index)
    feedScopeSample(0.0f, 0.0f);
  TEST_ASSERT_EQUAL_INT(
      static_cast<int>(ScopeCaptureState::WAITING_TRIGGER),
      static_cast<int>(scopeCaptureState));
  TEST_ASSERT_FALSE(scopeFrameReady);
  for (int index = 0; index < 128; ++index)
    TEST_ASSERT_EQUAL_INT(0, scopeCapture[index]);
}

void test_native_control_cutoff_curve_and_tempo_range() {
  resetRuntimeState();
  NativeArduino::analogValues[POT_CUTOFF] = 2048;
  readControlInputs();

  const float normalizedCutoff = 2048.0f / 4095.0f;
  TEST_ASSERT_FLOAT_WITHIN(
      0.00001f, 0.01f + normalizedCutoff * normalizedCutoff * 0.64f,
      vcf_Cutoff);

  setAnalogBaseline(4095);
  initControlInputs();
  for (uint8_t pin = POT_DRIVE; pin <= POT_TEMPO; ++pin) {
    NativeArduino::analogValues[pin] = 0;
  }
  readControlInputs();
  TEST_ASSERT_EQUAL_UINT32(1653, samplesPerStep);

  for (uint8_t pin = POT_DRIVE; pin <= POT_TEMPO; ++pin) {
    NativeArduino::analogValues[pin] = 4095;
  }
  for (int i = 0; i < 80; ++i) {
    readControlInputs();
  }
  TEST_ASSERT_EQUAL_UINT32(870, samplesPerStep);
}

void test_native_control_input_paths() {
  resetRuntimeState();
  setAnalogBaseline(1000);
  initControlInputs();

  for (uint8_t pin = POT_DRIVE; pin <= POT_TEMPO; ++pin) {
    TEST_ASSERT_EQUAL_INT(INPUT, NativeArduino::pinModes[pin]);
  }

  readControlInputs();
  TEST_ASSERT_FLOAT_WITHIN(0.0f, 2.0f, vca_Drive);

  NativeArduino::analogValues[POT_DRIVE] = 1063;
  readControlInputs();
  TEST_ASSERT_FLOAT_WITHIN(0.0f, 2.0f, vca_Drive);

  NativeArduino::analogValues[POT_DRIVE] = 1064;
  readControlInputs();
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.8f + (1064.0f / 4095.0f) * 4.7f,
                           vca_Drive);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f - (1064.0f / 4095.0f) * 0.2f,
                           vca_Makeup);

  NativeArduino::analogValues[POT_DRIVE] = 1164;
  readControlInputs();
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.8f + (1084.0f / 4095.0f) * 4.7f,
                           vca_Drive);

  NativeArduino::analogValues[POT_DRIVE] = 1064;
  readControlInputs();
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.8f + (1080.0f / 4095.0f) * 4.7f,
                           vca_Drive);

  for (uint8_t pin = POT_DRIVE; pin <= POT_TEMPO; ++pin) {
    NativeArduino::analogValues[pin] = 4095;
  }
  readControlInputs();
  TEST_ASSERT_FLOAT_WITHIN(
      0.0001f, 0.8f + (1683.0f / 4095.0f) * 4.7f, vca_Drive);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f - (1683.0f / 4095.0f) * 0.2f,
                           vca_Makeup);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.9992f, env_Decay);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.92f, vcf_Reso);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.65f, vcf_Cutoff);
  TEST_ASSERT_EQUAL_UINT32(870, samplesPerStep);

  for (uint8_t pin = POT_DRIVE; pin <= POT_TEMPO; ++pin) {
    NativeArduino::analogValues[pin] = 0;
  }
  for (int i = 0; i < 80; ++i) {
    readControlInputs();
  }
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.8f, vca_Drive);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f, vca_Makeup);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.985f, env_Decay);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, vcf_Reso);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.01f, vcf_Cutoff);
  TEST_ASSERT_EQUAL_UINT32(1653, samplesPerStep);

  resetRuntimeState();
  setAnalogBaseline(1000);
  initControlInputs();
  currentPattern = 2;
  NativeArduino::nowMs = 100;
  NativeArduino::digitalValues[BTN_PATTERN] = LOW;
  readControlInputs();
  NativeArduino::nowMs = 129;
  readControlInputs();
  TEST_ASSERT_EQUAL_INT(2, currentPattern);
  NativeArduino::nowMs = 130;
  readControlInputs();
  TEST_ASSERT_EQUAL_INT(2, currentPattern);

  NativeArduino::nowMs = 200;
  NativeArduino::digitalValues[BTN_PATTERN] = HIGH;
  readControlInputs();
  NativeArduino::nowMs = 230;
  readControlInputs();
  TEST_ASSERT_EQUAL_INT(0, currentPattern);

  NativeArduino::nowMs = 300;
  NativeArduino::digitalValues[BTN_BACKING] = LOW;
  readControlInputs();
  NativeArduino::nowMs = 330;
  readControlInputs();
  TEST_ASSERT_TRUE(backingEnabled);
  NativeArduino::nowMs = 400;
  NativeArduino::digitalValues[BTN_BACKING] = HIGH;
  readControlInputs();
  NativeArduino::nowMs = 430;
  readControlInputs();
  TEST_ASSERT_FALSE(backingEnabled);
  TEST_ASSERT_TRUE(patch_Bass_Solo);

  samplesPerStep = 1;
  currentPattern = 0;
  currentStep = 2;
  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_TRUE(cable_Bass_Gate);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 65.41f, cable_Bass_Freq);
  TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, cable_Backing_Out);
}

void test_native_button_short_and_long_actions() {
  resetRuntimeState();
  setAnalogBaseline(0);
  initControlInputs();
  TEST_ASSERT_EQUAL_INT(0, currentPattern);
  TEST_ASSERT_EQUAL_UINT8(BASS_MODE_PUNCH, bassMode);
  TEST_ASSERT_TRUE(backingEnabled);
  TEST_ASSERT_TRUE(grooveEnabled);
  TEST_ASSERT_EQUAL_INT(INPUT_PULLUP, NativeArduino::pinModes[BTN_PATTERN]);
  TEST_ASSERT_EQUAL_INT(INPUT_PULLUP, NativeArduino::pinModes[BTN_BACKING]);

  readControlInputs();
  TEST_ASSERT_EQUAL_INT(0, currentPattern);
  TEST_ASSERT_EQUAL_UINT8(BASS_MODE_PUNCH, bassMode);

  NativeArduino::nowMs = 100;
  NativeArduino::digitalValues[BTN_PATTERN] = LOW;
  readControlInputs();
  NativeArduino::nowMs = 130;
  readControlInputs();
  TEST_ASSERT_EQUAL_INT(0, currentPattern);
  NativeArduino::nowMs = 200;
  NativeArduino::digitalValues[BTN_PATTERN] = HIGH;
  readControlInputs();
  NativeArduino::nowMs = 230;
  readControlInputs();
  TEST_ASSERT_EQUAL_INT(1, currentPattern);
  TEST_ASSERT_EQUAL_UINT8(BASS_MODE_PUNCH, bassMode);

  NativeArduino::nowMs = 300;
  NativeArduino::digitalValues[BTN_PATTERN] = LOW;
  readControlInputs();
  NativeArduino::nowMs = 330;
  readControlInputs();
  NativeArduino::nowMs = 899;
  readControlInputs();
  TEST_ASSERT_EQUAL_UINT8(BASS_MODE_PUNCH, bassMode);
  NativeArduino::nowMs = 900;
  readControlInputs();
  TEST_ASSERT_EQUAL_UINT8(BASS_MODE_ACID, bassMode);
  NativeArduino::nowMs = 950;
  readControlInputs();
  TEST_ASSERT_EQUAL_UINT8(BASS_MODE_ACID, bassMode);
  NativeArduino::nowMs = 1000;
  NativeArduino::digitalValues[BTN_PATTERN] = HIGH;
  readControlInputs();
  NativeArduino::nowMs = 1030;
  readControlInputs();
  TEST_ASSERT_EQUAL_INT(1, currentPattern);

  NativeArduino::nowMs = 1100;
  NativeArduino::digitalValues[BTN_PATTERN] = LOW;
  readControlInputs();
  NativeArduino::nowMs = 1130;
  readControlInputs();
  NativeArduino::nowMs = 1700;
  readControlInputs();
  TEST_ASSERT_EQUAL_UINT8(BASS_MODE_ORGAN, bassMode);
  NativeArduino::nowMs = 1800;
  NativeArduino::digitalValues[BTN_PATTERN] = HIGH;
  readControlInputs();
  NativeArduino::nowMs = 1830;
  readControlInputs();

  NativeArduino::nowMs = 1900;
  NativeArduino::digitalValues[BTN_PATTERN] = LOW;
  readControlInputs();
  NativeArduino::nowMs = 1930;
  readControlInputs();
  NativeArduino::nowMs = 2500;
  readControlInputs();
  TEST_ASSERT_EQUAL_UINT8(BASS_MODE_PUNCH, bassMode);
  NativeArduino::nowMs = 2600;
  NativeArduino::digitalValues[BTN_PATTERN] = HIGH;
  readControlInputs();
  NativeArduino::nowMs = 2630;
  readControlInputs();
  TEST_ASSERT_EQUAL_INT(1, currentPattern);

  NativeArduino::nowMs = 2700;
  NativeArduino::digitalValues[BTN_BACKING] = LOW;
  readControlInputs();
  NativeArduino::nowMs = 2730;
  readControlInputs();
  TEST_ASSERT_TRUE(backingEnabled);
  NativeArduino::nowMs = 2800;
  NativeArduino::digitalValues[BTN_BACKING] = HIGH;
  readControlInputs();
  NativeArduino::nowMs = 2830;
  readControlInputs();
  TEST_ASSERT_FALSE(backingEnabled);
  TEST_ASSERT_TRUE(patch_Bass_Solo);

  NativeArduino::nowMs = 2900;
  NativeArduino::digitalValues[BTN_BACKING] = LOW;
  readControlInputs();
  NativeArduino::nowMs = 2930;
  readControlInputs();
  NativeArduino::nowMs = 3499;
  readControlInputs();
  TEST_ASSERT_TRUE(grooveEnabled);
  NativeArduino::nowMs = 3500;
  readControlInputs();
  TEST_ASSERT_FALSE(grooveEnabled);
  NativeArduino::nowMs = 3600;
  readControlInputs();
  TEST_ASSERT_FALSE(grooveEnabled);
  NativeArduino::digitalValues[BTN_BACKING] = HIGH;
  readControlInputs();
  NativeArduino::nowMs = 3630;
  readControlInputs();
  TEST_ASSERT_FALSE(backingEnabled);
}

void test_native_audio_timer_paths() {
  NativeArduino::ledcPin = PIN_AUDIO;
  TEST_ASSERT_INT_WITHIN(1, 964, mixAudioToPwm(1.0f, 1.0f));
  TEST_ASSERT_INT_WITHIN(1, 59, mixAudioToPwm(-1.0f, -1.0f));
  TEST_ASSERT_EQUAL_UINT32(409, mixAudioToPwm(1.0f, -1.0f));
  TEST_ASSERT_EQUAL_UINT32(695, mixAudioToPwm(1.0f, 0.0f));
  TEST_ASSERT_EQUAL_UINT32(797, mixAudioToPwm(0.0f, 1.0f));
  TEST_ASSERT_EQUAL_UINT32(971, mixAudioToPwm(10.0f, 10.0f));

  cable_Bass_Gate = true;
  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.45f;
  vcf_Cutoff = 0.42f;
  vca_Drive = 1000.0f;
  samplesPerStep = ULONG_MAX;
  sequencer_force_backing_state_for_test(0.493f, 1.0f, 0.01f, 1.0f);

  onAudioTimer();
  TEST_ASSERT_FLOAT_WITHIN(0.0f, 1.0f, cable_Bass_Final);
  TEST_ASSERT_TRUE(debugPwmOut > 511);
  TEST_ASSERT_EQUAL_UINT32(debugPwmOut, NativeArduino::lastPwmValue);
  TEST_ASSERT_EQUAL_UINT8(PIN_AUDIO, NativeArduino::lastPwmPin);
  TEST_ASSERT_EQUAL_UINT32(1, NativeArduino::ledcSetDutyCalls);
  TEST_ASSERT_EQUAL_UINT32(1, NativeArduino::ledcUpdateDutyCalls);

  sequencer_reset_state_for_test();
  analog_bass_reset_state_for_test();
  vcf_Cutoff = 2.0f;
  vcf_Reso = 0.0f;
  vca_Drive = 1000.0f;
  cable_Bass_Gate = true;
  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.75f;
  samplesPerStep = ULONG_MAX;
  sequencer_force_backing_state_for_test(0.0f, 1.0f, 0.4f, 1.0f);

  onAudioTimer();
  TEST_ASSERT_FLOAT_WITHIN(0.0f, -1.0f, cable_Bass_Final);
  TEST_ASSERT_TRUE(debugPwmOut < 512);
  TEST_ASSERT_EQUAL_UINT32(debugPwmOut, NativeArduino::lastPwmValue);

  sequencer_reset_state_for_test();
  analog_bass_reset_state_for_test();
  backingEnabled = false;
  cable_Bass_Gate = false;
  cable_Bass_Freq = 0.0f;
  onAudioTimer();
  TEST_ASSERT_EQUAL_UINT32(511, debugPwmOut);
}

void test_native_worst_case_timer_load() {
  constexpr std::uint32_t kIterations = 100000;
  constexpr std::uint64_t kMaxNativeCallbackNs = 2268;

  vcf_Cutoff = 0.65f;
  vcf_Reso = 0.92f;
  env_Decay = 0.9992f;
  vca_Drive = 5.5f;
  vca_Makeup = 0.8f;
  backingEnabled = true;
  samplesPerStep = 1;
  currentPattern = 2;
  currentStep = 0;
  cable_Bass_Gate = true;
  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.45f;
  supplyHeadroom = 0.85f;
  sequencer_force_backing_state_for_test(0.49f, 1.0f, 0.34f, 1.0f);

  const NativeTiming::Results timing =
      NativeTiming::measure(processAudioSample, kIterations);
  std::printf("processAudioSample worst-load: avg=%llu ns, p99.9=%llu ns, "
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

void test_native_setup_failure_paths() {
  NativeArduino::ledcTimerConfigResult = false;
  setup();
  TEST_ASSERT_EQUAL_UINT32(1, NativeArduino::ledcTimerConfigCalls);
  TEST_ASSERT_EQUAL_UINT32(0, NativeArduino::ledcChannelConfigCalls);
  TEST_ASSERT_EQUAL_UINT32(0, NativeArduino::timerBeginCalls);
  TEST_ASSERT_EQUAL_UINT32(0, NativeArduino::ledcSetDutyCalls);
  TEST_ASSERT_EQUAL_UINT32(1, ui_display_init_calls_for_test());

  NativeArduino::reset();
  sequencer_reset_state_for_test();
  control_inputs_reset_state_for_test();
  ui_display_reset_state_for_test();
  NativeArduino::ledcChannelConfigResult = false;
  setup();
  TEST_ASSERT_EQUAL_UINT32(1, NativeArduino::ledcTimerConfigCalls);
  TEST_ASSERT_EQUAL_UINT32(1, NativeArduino::ledcChannelConfigCalls);
  TEST_ASSERT_EQUAL_UINT32(0, NativeArduino::timerBeginCalls);

  NativeArduino::reset();
  sequencer_reset_state_for_test();
  control_inputs_reset_state_for_test();
  ui_display_reset_state_for_test();
  NativeArduino::timerBeginReturnsNull = true;
  setup();
  TEST_ASSERT_EQUAL_UINT32(1, NativeArduino::ledcTimerConfigCalls);
  TEST_ASSERT_EQUAL_UINT32(1, NativeArduino::ledcChannelConfigCalls);
  TEST_ASSERT_EQUAL_UINT32(1, NativeArduino::timerBeginCalls);
  TEST_ASSERT_EQUAL_UINT32(0, NativeArduino::timerAttachCalls);
  TEST_ASSERT_EQUAL_UINT32(0, NativeArduino::timerAlarmCalls);
}

void test_native_main_loop_integration() {
  for (uint8_t pin = POT_DRIVE; pin <= POT_TEMPO; ++pin) {
    NativeArduino::analogValues[pin] = 1000;
  }
  NativeArduino::digitalValues[BTN_PATTERN] = HIGH;
  NativeArduino::digitalValues[BTN_BACKING] = HIGH;
  setup();

  TEST_ASSERT_EQUAL_UINT32(0, Serial.beginCalls);
  TEST_ASSERT_EQUAL_UINT32(1, ui_display_init_calls_for_test());
  TEST_ASSERT_EQUAL_UINT32(1, NativeArduino::ledcTimerConfigCalls);
  TEST_ASSERT_EQUAL_UINT32(1, NativeArduino::ledcChannelConfigCalls);
  TEST_ASSERT_EQUAL_UINT8(PIN_AUDIO, NativeArduino::ledcPin);
  TEST_ASSERT_EQUAL_UINT32(78125, NativeArduino::ledcFrequency);
  TEST_ASSERT_EQUAL_UINT8(10, NativeArduino::ledcResolution);
  TEST_ASSERT_EQUAL_UINT8(LEDC_LOW_SPEED_MODE, NativeArduino::ledcMode);
  TEST_ASSERT_EQUAL_UINT8(LEDC_CHANNEL_0, NativeArduino::ledcChannel);
  TEST_ASSERT_EQUAL_UINT8(LEDC_TIMER_0, NativeArduino::ledcTimer);
  TEST_ASSERT_EQUAL_UINT32(512, NativeArduino::ledcInitialDuty);
  TEST_ASSERT_EQUAL_UINT32(512, NativeArduino::lastPwmValue);
  TEST_ASSERT_EQUAL_UINT32(1, NativeArduino::timerAttachCalls);
  TEST_ASSERT_EQUAL_UINT32(1, NativeArduino::timerAlarmCalls);
  TEST_ASSERT_EQUAL_PTR(onAudioTimer, NativeArduino::attachedTimerCallback);
  TEST_ASSERT_EQUAL_UINT32(20000000, NativeArduino::timerBeginFrequency);
  TEST_ASSERT_EQUAL_UINT32(20000000 / SAMPLE_RATE, NativeArduino::timerAlarmValue);
  TEST_ASSERT_TRUE(NativeArduino::timerAlarmAutoreload);
  TEST_ASSERT_EQUAL_UINT32(0, NativeArduino::timerAlarmReloadCount);

  NativeArduino::analogValues[POT_DRIVE] = 4095;
  NativeArduino::digitalValues[BTN_PATTERN] = LOW;
  NativeArduino::nowMs = 2030;
  const uint32_t serialWritesBeforeLoop = Serial.printCalls;
  loop();
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 5.5f, vca_Drive);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.8f, vca_Makeup);
  TEST_ASSERT_EQUAL_INT(0, currentPattern);
  TEST_ASSERT_EQUAL_UINT32(1, ui_display_update_calls_for_test());
  TEST_ASSERT_EQUAL_UINT32(serialWritesBeforeLoop, Serial.printCalls);

  NativeArduino::nowMs = 2059;
  const uint32_t serialWritesBeforeQuietLoop = Serial.printCalls;
  loop();
  TEST_ASSERT_EQUAL_INT(0, currentPattern);
  TEST_ASSERT_EQUAL_UINT32(serialWritesBeforeQuietLoop, Serial.printCalls);

  NativeArduino::nowMs = 2060;
  loop();
  TEST_ASSERT_EQUAL_INT(0, currentPattern);

  NativeArduino::nowMs = 2070;
  NativeArduino::digitalValues[BTN_PATTERN] = HIGH;
  loop();
  TEST_ASSERT_EQUAL_INT(0, currentPattern);

  NativeArduino::nowMs = 2100;
  loop();
  TEST_ASSERT_EQUAL_INT(1, currentPattern);
  TEST_ASSERT_EQUAL_UINT32(5, ui_display_update_calls_for_test());

  for (uint32_t i = 0; i < samplesPerStep; ++i) {
    onAudioTimer();
  }
  TEST_ASSERT_EQUAL_INT(1, currentStep);
  TEST_ASSERT_TRUE(cable_Bass_Gate);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 49.00f, cable_Bass_Freq);
  TEST_ASSERT_TRUE(debugPwmOut <= 1023);
  TEST_ASSERT_EQUAL_UINT32(debugPwmOut, NativeArduino::lastPwmValue);
  TEST_ASSERT_EQUAL_UINT8(PIN_AUDIO, NativeArduino::lastPwmPin);
  TEST_ASSERT_EQUAL_UINT32(samplesPerStep, NativeArduino::ledcSetDutyCalls);
  TEST_ASSERT_EQUAL_UINT32(samplesPerStep, NativeArduino::ledcUpdateDutyCalls);
}

void test_native_pwm_error_reporting() {
  NativeArduino::ledcSetDutyResult = false;
  onAudioTimer();
  TEST_ASSERT_EQUAL_UINT32(1, audioPwmErrorCount);
  TEST_ASSERT_EQUAL_UINT32(0, NativeArduino::ledcUpdateDutyCalls);

  NativeArduino::ledcSetDutyResult = true;
  NativeArduino::ledcUpdateDutyResult = false;
  onAudioTimer();
  TEST_ASSERT_EQUAL_UINT32(2, audioPwmErrorCount);
  TEST_ASSERT_EQUAL_UINT32(1, NativeArduino::ledcUpdateDutyCalls);
}

void test_native_ui_render_and_refresh() {
  NativeDisplay::beginResult = true;
  NativeArduino::nowMs = 42;
  currentPattern = 2;
  currentStep = 15;
  backingEnabled = false;
  vca_Drive = 3.26f;
  env_Decay = 0.98766f;
  vcf_Reso = 0.42f;
  vcf_Cutoff = 0.37f;
  samplesPerStep = 1000;

  initUI();

  TEST_ASSERT_EQUAL_UINT32(1, NativeWire::beginCalls);
  TEST_ASSERT_EQUAL_INT(I2C_SDA, NativeWire::sdaPin);
  TEST_ASSERT_EQUAL_INT(I2C_SCL, NativeWire::sclPin);
  TEST_ASSERT_EQUAL_UINT32(400000, NativeWire::clockFrequency);
  TEST_ASSERT_EQUAL_UINT32(1, NativeDisplay::beginCalls);
  TEST_ASSERT_EQUAL_UINT8(0x3C, NativeDisplay::beginAddress);
  TEST_ASSERT_EQUAL_UINT32(1, NativeDisplay::displayCalls);
  TEST_ASSERT_EQUAL_UINT32(5, NativeDisplay::drawRectCalls);
  TEST_ASSERT_EQUAL_UINT32(0, NativeDisplay::fillRectCalls);
  TEST_ASSERT_EQUAL_UINT32(127, NativeDisplay::drawLineCalls);
  TEST_ASSERT_EQUAL_UINT32(32, NativeDisplay::drawPixelCalls);
  TEST_ASSERT_EQUAL_INT(30, NativeDisplay::lastLineY0);
  TEST_ASSERT_EQUAL_INT(30, NativeDisplay::lastLineY1);
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "P3 PCH 165 BPM SOLO"));
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "DRV"));
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "DEC"));
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "RES"));
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "CUT"));
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "BPM"));

  initControlInputs();
  NativeArduino::analogValues[POT_DRIVE] = 4095;
  readControlInputs();
  backingEnabled = false;
  samplesPerStep = ULONG_MAX;
  cable_Bass_Freq = 220.0f;
  cable_Bass_Gate = true;
  for (int i = 0; i < 2048; ++i)
    processAudioSample();
  TEST_ASSERT_TRUE(scopeFrameReady);

  samplesPerStep = 1000;
  NativeArduino::nowMs = 91;
  updateControlsAndUI();
  TEST_ASSERT_EQUAL_UINT32(1, NativeDisplay::displayCalls);

  NativeArduino::nowMs = 92;
  updateControlsAndUI();
  TEST_ASSERT_EQUAL_UINT32(2, NativeDisplay::displayCalls);
  TEST_ASSERT_EQUAL_UINT32(254, NativeDisplay::drawLineCalls);
  TEST_ASSERT_EQUAL_UINT32(64, NativeDisplay::drawPixelCalls);
  TEST_ASSERT_EQUAL_INT(126, NativeDisplay::lastLineX0);
  TEST_ASSERT_EQUAL_INT(127, NativeDisplay::lastLineX1);
  TEST_ASSERT_EQUAL_UINT32(10, NativeDisplay::drawRectCalls);
  TEST_ASSERT_EQUAL_UINT32(1, NativeDisplay::fillRectCalls);
  TEST_ASSERT_EQUAL_INT(2, NativeDisplay::lastFillX);
  TEST_ASSERT_EQUAL_INT(60, NativeDisplay::lastFillY);
  TEST_ASSERT_EQUAL_INT(20, NativeDisplay::lastFillWidth);
  TEST_ASSERT_EQUAL_INT(3, NativeDisplay::lastFillHeight);
  TEST_ASSERT_FALSE(scopeFrameReady);
  TEST_ASSERT_EQUAL_INT(
      static_cast<int>(ScopeCaptureState::WAITING_TRIGGER),
      static_cast<int>(scopeCaptureState));
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "P3 PCH 165 BPM SOLO"));

  const int heldY0 = NativeDisplay::lastLineY0;
  const int heldY1 = NativeDisplay::lastLineY1;
  for (int index = 0; index < 512; ++index)
    scope_capture_sample_for_test(0.0f, 0.0f);
  TEST_ASSERT_FALSE(scopeFrameReady);
  TEST_ASSERT_EQUAL_INT(
      static_cast<int>(ScopeCaptureState::WAITING_TRIGGER),
      static_cast<int>(scopeCaptureState));

  NativeArduino::nowMs = 141;
  updateControlsAndUI();
  NativeArduino::nowMs = 142;
  updateControlsAndUI();
  TEST_ASSERT_EQUAL_UINT32(3, NativeDisplay::displayCalls);
  TEST_ASSERT_EQUAL_INT(heldY0, NativeDisplay::lastLineY0);
  TEST_ASSERT_EQUAL_INT(heldY1, NativeDisplay::lastLineY1);

  const float replacementSample = heldY0 == 17 ? -0.75f : 0.75f;
  feedScopeSample(-0.25f, 0.2f);
  feedScopeSample(0.25f, 0.2f);
  for (int index = 0; index < 127; ++index)
    feedScopeSample(replacementSample, 0.2f);
  TEST_ASSERT_TRUE(scopeFrameReady);

  NativeArduino::nowMs = 192;
  updateControlsAndUI();
  const int replacementY =
      replacementSample > 0.0f ? 17 : 43;
  TEST_ASSERT_EQUAL_UINT32(4, NativeDisplay::displayCalls);
  TEST_ASSERT_EQUAL_INT(replacementY, NativeDisplay::lastLineY0);
  TEST_ASSERT_EQUAL_INT(replacementY, NativeDisplay::lastLineY1);
  TEST_ASSERT_FALSE(scopeFrameReady);
}

void test_native_ui_invalid_state_and_missing_display() {
  currentPattern = 99;
  currentStep = 16;
  samplesPerStep = 0;
  initUI();
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "P? PCH --- BPM FULL"));
  TEST_ASSERT_EQUAL_UINT32(5, NativeDisplay::drawRectCalls);
  TEST_ASSERT_EQUAL_UINT32(0, NativeDisplay::fillRectCalls);
  TEST_ASSERT_EQUAL_UINT32(127, NativeDisplay::drawLineCalls);
  TEST_ASSERT_EQUAL_UINT32(32, NativeDisplay::drawPixelCalls);

  ui_display_reset_state_for_test();
  NativeDisplay::beginResult = false;
  initUI();
  NativeArduino::nowMs += 1000;
  updateControlsAndUI();
  TEST_ASSERT_EQUAL_UINT32(1, NativeDisplay::beginCalls);
  TEST_ASSERT_EQUAL_UINT32(0, NativeDisplay::displayCalls);
  TEST_ASSERT_TRUE(Serial.printCalls > 0);
}
