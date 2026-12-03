#pragma once

#include <cstdint>

#define HIGH 1
#define LOW 0
#define INPUT 0
#define INPUT_PULLUP 2
#define INPUT_PULLDOWN 3

#ifndef IRAM_ATTR
#define IRAM_ATTR
#endif
#ifndef DRAM_ATTR
#define DRAM_ATTR
#endif

class HardwareSerial {
 public:
  uint32_t beginCalls = 0;
  uint32_t printCalls = 0;
  unsigned long baudRate = 0;

  void begin(unsigned long baud) {
    ++beginCalls;
    baudRate = baud;
  }

  template <typename T>
  void print(const T&) {
    ++printCalls;
  }

  template <typename T>
  void println(const T&) {
    ++printCalls;
  }

  void println() {
    ++printCalls;
  }
};

struct hw_timer_t {};

extern HardwareSerial Serial;

namespace NativeArduino {
extern int analogValues[64];
extern int digitalValues[64];
extern int pinModes[64];
extern unsigned long nowMs;
extern uint32_t lastPwmValue;
extern uint8_t lastPwmPin;
extern bool ledcTimerConfigResult;
extern bool ledcChannelConfigResult;
extern bool ledcSetDutyResult;
extern bool ledcUpdateDutyResult;
extern bool timerBeginReturnsNull;
extern uint32_t ledcTimerConfigCalls;
extern uint32_t ledcChannelConfigCalls;
extern uint32_t ledcSetDutyCalls;
extern uint32_t ledcUpdateDutyCalls;
extern uint32_t timerBeginCalls;
extern uint32_t timerBeginFrequency;
extern uint32_t timerAttachCalls;
extern uint32_t timerAlarmCalls;
extern uint8_t ledcPin;
extern uint8_t ledcMode;
extern uint8_t ledcChannel;
extern uint8_t ledcTimer;
extern uint32_t ledcFrequency;
extern uint8_t ledcResolution;
extern uint32_t ledcInitialDuty;
extern uint64_t timerAlarmValue;
extern bool timerAlarmAutoreload;
extern uint64_t timerAlarmReloadCount;
extern void (*attachedTimerCallback)();

void reset();
}

void pinMode(uint8_t pin, int mode);
int analogRead(uint8_t pin);
int digitalRead(uint8_t pin);
unsigned long millis();
void delay(unsigned long duration);
hw_timer_t* timerBegin(uint32_t frequency);
void timerAttachInterrupt(hw_timer_t* timer, void (*callback)());
void timerAlarm(hw_timer_t* timer, uint64_t alarmValue, bool autoreload,
                uint64_t reloadCount);
