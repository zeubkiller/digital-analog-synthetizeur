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
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 130.81f, cable_Bass_Freq);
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

void test_native_sequencer_gate_timeout() {
  backingEnabled = false;
  samplesPerStep = 1000;
  cable_Bass_Gate = true;

  for (int i = 0; i < 120; ++i) {
    module_ESP32_SequencerAndBacking();
  }
  TEST_ASSERT_TRUE(cable_Bass_Gate);

  module_ESP32_SequencerAndBacking();
  TEST_ASSERT_FALSE(cable_Bass_Gate);
}

void test_native_control_input_paths() {
  resetRuntimeState();
  setAnalogBaseline(1000);
  initControlInputs();

  readControlInputs();
  TEST_ASSERT_FLOAT_WITHIN(0.0f, 2.0f, vca_Drive);

  NativeArduino::analogValues[POT_DRIVE] = 1255;
  readControlInputs();
  TEST_ASSERT_FLOAT_WITHIN(0.0f, 2.0f, vca_Drive);

  NativeArduino::analogValues[POT_DRIVE] = 1256;
  readControlInputs();
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.5f + (1256.0f / 4095.0f) * 3.5f,
                           vca_Drive);

  for (uint8_t pin = POT_DRIVE; pin <= POT_TEMPO; ++pin) {
    NativeArduino::analogValues[pin] = 4095;
  }
  readControlInputs();
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 4.0f, vca_Drive);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.9998f, env_Decay);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.75f, vcf_Reso);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.88f, vcf_Cutoff);
  TEST_ASSERT_EQUAL_UINT32(1200, samplesPerStep);

  for (uint8_t pin = POT_DRIVE; pin <= POT_TEMPO; ++pin) {
    NativeArduino::analogValues[pin] = 0;
  }
  readControlInputs();
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.5f, vca_Drive);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.990f, env_Decay);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, vcf_Reso);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.02f, vcf_Cutoff);
  TEST_ASSERT_EQUAL_UINT32(6000, samplesPerStep);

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
  TEST_ASSERT_EQUAL_INT(0, currentPattern);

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
  TEST_ASSERT_FALSE(backingEnabled);
}

void test_native_audio_timer_paths() {
  NativeArduino::ledcPin = PIN_AUDIO;
  TEST_ASSERT_INT_WITHIN(1, 958, mixAudioToPwm(1.0f, 1.0f));
  TEST_ASSERT_INT_WITHIN(1, 63, mixAudioToPwm(-1.0f, -1.0f));
  TEST_ASSERT_EQUAL_UINT32(511, mixAudioToPwm(1.0f, -1.0f));
  TEST_ASSERT_EQUAL_UINT32(971, mixAudioToPwm(10.0f, 10.0f));

  cable_Bass_Gate = true;
  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.45f;
  vcf_Cutoff = 0.88f;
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
  cable_Bass_Freq = 0.0f;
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

  vcf_Cutoff = 0.88f;
  vcf_Reso = 0.75f;
  env_Decay = 0.9998f;
  vca_Drive = 4.0f;
  backingEnabled = true;
  samplesPerStep = 1;
  currentPattern = 2;
  currentStep = 0;
  cable_Bass_Gate = true;
  cable_Bass_Freq = static_cast<float>(SAMPLE_RATE) * 0.45f;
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

  TEST_ASSERT_EQUAL_UINT32(1, Serial.beginCalls);
  TEST_ASSERT_EQUAL_UINT32(115200, Serial.baudRate);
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
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 4.0f, vca_Drive);
  TEST_ASSERT_EQUAL_INT(0, currentPattern);
  TEST_ASSERT_EQUAL_UINT32(1, ui_display_update_calls_for_test());
  TEST_ASSERT_TRUE(Serial.printCalls > serialWritesBeforeLoop);

  NativeArduino::nowMs = 2059;
  const uint32_t serialWritesBeforeQuietLoop = Serial.printCalls;
  loop();
  TEST_ASSERT_EQUAL_INT(0, currentPattern);
  TEST_ASSERT_EQUAL_UINT32(serialWritesBeforeQuietLoop, Serial.printCalls);

  NativeArduino::nowMs = 2060;
  loop();
  TEST_ASSERT_EQUAL_INT(1, currentPattern);
  TEST_ASSERT_EQUAL_UINT32(3, ui_display_update_calls_for_test());

  for (uint32_t i = 0; i < samplesPerStep; ++i) {
    onAudioTimer();
  }
  TEST_ASSERT_EQUAL_INT(1, currentStep);
  TEST_ASSERT_TRUE(cable_Bass_Gate);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 65.41f, cable_Bass_Freq);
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
  TEST_ASSERT_EQUAL_UINT32(16, NativeDisplay::drawRectCalls);
  TEST_ASSERT_EQUAL_UINT32(1, NativeDisplay::fillRectCalls);
  TEST_ASSERT_EQUAL_INT(120, NativeDisplay::lastFillX);
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "SONG: PATTERN 3 /3"));
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "BACK: OFF  STEP: 15"));
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "DRV: 3.3"));
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "DEC: 0.9877"));
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "RES: 0.42"));
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "CUT: 0.37"));
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "BPM: 330"));

  currentPattern = 0;
  currentStep = 3;
  backingEnabled = true;
  NativeArduino::nowMs = 141;
  updateControlsAndUI();
  TEST_ASSERT_EQUAL_UINT32(1, NativeDisplay::displayCalls);

  NativeArduino::nowMs = 142;
  updateControlsAndUI();
  TEST_ASSERT_EQUAL_UINT32(2, NativeDisplay::displayCalls);
  TEST_ASSERT_EQUAL_UINT32(32, NativeDisplay::drawRectCalls);
  TEST_ASSERT_EQUAL_INT(24, NativeDisplay::lastFillX);
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "SONG: PATTERN 1 /3"));
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "BACK: ON  STEP: 03"));
}

void test_native_ui_invalid_state_and_missing_display() {
  currentPattern = 99;
  currentStep = 16;
  samplesPerStep = 0;
  initUI();
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "SONG: UNKNOWN /3"));
  TEST_ASSERT_NOT_NULL(std::strstr(NativeDisplay::text, "BPM: ---"));
  TEST_ASSERT_EQUAL_UINT32(0, NativeDisplay::drawRectCalls);
  TEST_ASSERT_EQUAL_UINT32(0, NativeDisplay::fillRectCalls);

  ui_display_reset_state_for_test();
  NativeDisplay::beginResult = false;
  initUI();
  NativeArduino::nowMs += 1000;
  updateControlsAndUI();
  TEST_ASSERT_EQUAL_UINT32(1, NativeDisplay::beginCalls);
  TEST_ASSERT_EQUAL_UINT32(0, NativeDisplay::displayCalls);
  TEST_ASSERT_TRUE(Serial.printCalls > 0);
}
