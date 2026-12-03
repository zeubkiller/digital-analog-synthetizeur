#include <Arduino.h>
#include <Adafruit_SSD1306.h>
#include <driver/ledc.h>

HardwareSerial Serial;
TwoWire Wire;

namespace NativeWire {
uint32_t beginCalls = 0;
int sdaPin = -1;
int sclPin = -1;
uint32_t clockFrequency = 0;

void reset() {
  beginCalls = 0;
  sdaPin = -1;
  sclPin = -1;
  clockFrequency = 0;
}
}

namespace NativeDisplay {
bool beginResult = true;
uint32_t beginCalls = 0;
uint8_t beginAddress = 0;
uint32_t displayCalls = 0;
uint32_t drawPixelCalls = 0;
uint32_t drawLineCalls = 0;
uint32_t drawRectCalls = 0;
uint32_t fillRectCalls = 0;
int lastFillX = -1;
int lastFillY = -1;
int lastFillWidth = -1;
int lastFillHeight = -1;
int lastLineX0 = -1;
int lastLineY0 = -1;
int lastLineX1 = -1;
int lastLineY1 = -1;
char text[512] = {};
uint32_t textLength = 0;

void reset() {
  beginResult = true;
  beginCalls = 0;
  beginAddress = 0;
  displayCalls = 0;
  drawPixelCalls = 0;
  drawLineCalls = 0;
  drawRectCalls = 0;
  fillRectCalls = 0;
  lastFillX = -1;
  lastFillY = -1;
  lastFillWidth = -1;
  lastFillHeight = -1;
  lastLineX0 = -1;
  lastLineY0 = -1;
  lastLineX1 = -1;
  lastLineY1 = -1;
  textLength = 0;
  text[0] = '\0';
}

void append(const char *value) {
  const size_t remaining = sizeof(text) - textLength;
  if (remaining <= 1) return;

  const size_t length = std::strlen(value);
  const size_t copied = length < remaining - 1 ? length : remaining - 1;
  std::memcpy(text + textLength, value, copied);
  textLength += static_cast<uint32_t>(copied);
  text[textLength] = '\0';
}
}

namespace NativeArduino {
int analogValues[64] = {};
int digitalValues[64] = {};
int pinModes[64] = {};
unsigned long nowMs = 0;
uint32_t lastPwmValue = 0;
uint8_t lastPwmPin = 0;
bool ledcTimerConfigResult = true;
bool ledcChannelConfigResult = true;
bool ledcSetDutyResult = true;
bool ledcUpdateDutyResult = true;
bool timerBeginReturnsNull = false;
uint32_t ledcTimerConfigCalls = 0;
uint32_t ledcChannelConfigCalls = 0;
uint32_t ledcSetDutyCalls = 0;
uint32_t ledcUpdateDutyCalls = 0;
uint32_t timerBeginCalls = 0;
uint32_t timerBeginFrequency = 0;
uint32_t timerAttachCalls = 0;
uint32_t timerAlarmCalls = 0;
uint8_t ledcPin = 0;
uint8_t ledcMode = 0;
uint8_t ledcChannel = 0;
uint8_t ledcTimer = 0;
uint32_t ledcFrequency = 0;
uint8_t ledcResolution = 0;
uint32_t ledcInitialDuty = 0;
uint64_t timerAlarmValue = 0;
bool timerAlarmAutoreload = false;
uint64_t timerAlarmReloadCount = 0;
void (*attachedTimerCallback)() = nullptr;

void reset() {
  for (int& value : analogValues) value = 0;
  for (int& value : digitalValues) value = HIGH;
  for (int& mode : pinModes) mode = -1;
  nowMs = 0;
  lastPwmValue = 0;
  lastPwmPin = 0;
  ledcTimerConfigResult = true;
  ledcChannelConfigResult = true;
  ledcSetDutyResult = true;
  ledcUpdateDutyResult = true;
  timerBeginReturnsNull = false;
  ledcTimerConfigCalls = 0;
  ledcChannelConfigCalls = 0;
  ledcSetDutyCalls = 0;
  ledcUpdateDutyCalls = 0;
  timerBeginCalls = 0;
  timerBeginFrequency = 0;
  timerAttachCalls = 0;
  timerAlarmCalls = 0;
  ledcPin = 0;
  ledcMode = 0;
  ledcChannel = 0;
  ledcTimer = 0;
  ledcFrequency = 0;
  ledcResolution = 0;
  ledcInitialDuty = 0;
  timerAlarmValue = 0;
  timerAlarmAutoreload = false;
  timerAlarmReloadCount = 0;
  attachedTimerCallback = nullptr;
  Serial.beginCalls = 0;
  Serial.printCalls = 0;
  Serial.baudRate = 0;
}
}

void pinMode(uint8_t pin, int mode) {
  NativeArduino::pinModes[pin] = mode;
}

int analogRead(uint8_t pin) {
  return NativeArduino::analogValues[pin];
}

int digitalRead(uint8_t pin) {
  return NativeArduino::digitalValues[pin];
}

unsigned long millis() {
  return NativeArduino::nowMs;
}

void delay(unsigned long duration) {
  NativeArduino::nowMs += duration;
}

esp_err_t ledc_timer_config(const ledc_timer_config_t *config) {
  ++NativeArduino::ledcTimerConfigCalls;
  NativeArduino::ledcMode = static_cast<uint8_t>(config->speed_mode);
  NativeArduino::ledcTimer = static_cast<uint8_t>(config->timer_num);
  NativeArduino::ledcFrequency = config->freq_hz;
  NativeArduino::ledcResolution =
      static_cast<uint8_t>(config->duty_resolution);
  return NativeArduino::ledcTimerConfigResult ? ESP_OK : ESP_FAIL;
}

esp_err_t ledc_channel_config(const ledc_channel_config_t *config) {
  ++NativeArduino::ledcChannelConfigCalls;
  NativeArduino::ledcPin = static_cast<uint8_t>(config->gpio_num);
  NativeArduino::ledcMode = static_cast<uint8_t>(config->speed_mode);
  NativeArduino::ledcChannel = static_cast<uint8_t>(config->channel);
  NativeArduino::ledcTimer = static_cast<uint8_t>(config->timer_sel);
  NativeArduino::ledcInitialDuty = config->duty;
  NativeArduino::lastPwmPin = static_cast<uint8_t>(config->gpio_num);
  NativeArduino::lastPwmValue = config->duty;
  return NativeArduino::ledcChannelConfigResult ? ESP_OK : ESP_FAIL;
}

esp_err_t ledc_set_duty(ledc_mode_t, ledc_channel_t, uint32_t duty) {
  ++NativeArduino::ledcSetDutyCalls;
  NativeArduino::lastPwmPin = NativeArduino::ledcPin;
  NativeArduino::lastPwmValue = duty;
  return NativeArduino::ledcSetDutyResult ? ESP_OK : ESP_FAIL;
}

esp_err_t ledc_update_duty(ledc_mode_t, ledc_channel_t) {
  ++NativeArduino::ledcUpdateDutyCalls;
  return NativeArduino::ledcUpdateDutyResult ? ESP_OK : ESP_FAIL;
}

hw_timer_t* timerBegin(uint32_t frequency) {
  ++NativeArduino::timerBeginCalls;
  NativeArduino::timerBeginFrequency = frequency;
  if (NativeArduino::timerBeginReturnsNull) return nullptr;
  static hw_timer_t timer;
  return &timer;
}

void timerAttachInterrupt(hw_timer_t*, void (*callback)()) {
  ++NativeArduino::timerAttachCalls;
  NativeArduino::attachedTimerCallback = callback;
}

void timerAlarm(hw_timer_t*, uint64_t alarmValue, bool autoreload,
                uint64_t reloadCount) {
  ++NativeArduino::timerAlarmCalls;
  NativeArduino::timerAlarmValue = alarmValue;
  NativeArduino::timerAlarmAutoreload = autoreload;
  NativeArduino::timerAlarmReloadCount = reloadCount;
}
