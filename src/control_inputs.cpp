#include <Arduino.h>
#include <cstdlib>
#include "control_inputs.h"
#include "patch_cables.h"
#include "pins.h"

namespace
{
constexpr uint16_t ADC_MAX_VALUE = 4095;
constexpr int POT_ACTIVATION_DELTA = 256;
constexpr unsigned long BUTTON_DEBOUNCE_MS = 30;

const uint8_t potPins[] = {
    POT_DRIVE,
    POT_DECAY,
    POT_RESO,
    POT_CUTOFF,
    POT_TEMPO};

int potBaselines[5] = {};
bool potControlsActive[5] = {};

int patternButtonReading = HIGH;
int patternButtonState = HIGH;
unsigned long patternButtonChangedAt = 0;

int backingButtonReading = HIGH;
int backingButtonState = HIGH;
unsigned long backingButtonChangedAt = 0;

bool potIsActive(uint8_t index, int reading)
{
  if (!potControlsActive[index])
  {
    if (abs(reading - potBaselines[index]) < POT_ACTIVATION_DELTA)
      return false;

    potControlsActive[index] = true;
  }

  return true;
}

bool buttonPressed(int reading, int &lastReading, int &stableState, unsigned long &changedAt)
{
  if (reading != lastReading)
  {
    lastReading = reading;
    changedAt = millis();
  }

  if (lastReading != stableState && millis() - changedAt >= BUTTON_DEBOUNCE_MS)
  {
    stableState = lastReading;
    return stableState == LOW;
  }

  return false;
}
}

int in_Drive = 0;
int in_Decay = 0;
int in_Reso = 0;
int in_Cutoff = 0;
int in_Tempo = 0;
int in_Pattern = HIGH;
int in_Backing = HIGH;

void initControlInputs()
{
  for (uint8_t i = 0; i < 5; ++i)
  {
    pinMode(potPins[i], INPUT_PULLDOWN);
    potBaselines[i] = analogRead(potPins[i]);
  }

  pinMode(BTN_PATTERN, INPUT_PULLUP);
  pinMode(BTN_BACKING, INPUT_PULLUP);

  patternButtonReading = patternButtonState = digitalRead(BTN_PATTERN);
  backingButtonReading = backingButtonState = digitalRead(BTN_BACKING);
}

void readControlInputs()
{
  in_Drive = analogRead(POT_DRIVE);
  in_Decay = analogRead(POT_DECAY);
  in_Reso = analogRead(POT_RESO);
  in_Cutoff = analogRead(POT_CUTOFF);
  in_Tempo = analogRead(POT_TEMPO);
  in_Pattern = digitalRead(BTN_PATTERN);
  in_Backing = digitalRead(BTN_BACKING);

  if (potIsActive(0, in_Drive))
    vca_Drive = 0.5f + (static_cast<float>(in_Drive) / ADC_MAX_VALUE) * 3.5f;

  if (potIsActive(1, in_Decay))
    env_Decay = 0.990f + (static_cast<float>(in_Decay) / ADC_MAX_VALUE) * 0.0098f;

  if (potIsActive(2, in_Reso))
    vcf_Reso = (static_cast<float>(in_Reso) / ADC_MAX_VALUE) * 0.75f;

  if (potIsActive(3, in_Cutoff))
    vcf_Cutoff = 0.02f + (static_cast<float>(in_Cutoff) / ADC_MAX_VALUE) * 0.86f;

  if (potIsActive(4, in_Tempo))
    samplesPerStep = 6000UL - (static_cast<unsigned long>(in_Tempo) * 4800UL) / ADC_MAX_VALUE;

  if (buttonPressed(in_Pattern, patternButtonReading, patternButtonState, patternButtonChangedAt))
    currentPattern = (currentPattern + 1) % 3;

  if (buttonPressed(in_Backing, backingButtonReading, backingButtonState, backingButtonChangedAt))
    backingEnabled = !backingEnabled;
}

#if defined(NATIVE_TESTING)
void control_inputs_reset_state_for_test()
{
  for (uint8_t i = 0; i < 5; ++i)
  {
    potBaselines[i] = 0;
    potControlsActive[i] = false;
  }
  patternButtonReading = HIGH;
  patternButtonState = HIGH;
  patternButtonChangedAt = 0;
  backingButtonReading = HIGH;
  backingButtonState = HIGH;
  backingButtonChangedAt = 0;
  in_Drive = 0;
  in_Decay = 0;
  in_Reso = 0;
  in_Cutoff = 0;
  in_Tempo = 0;
  in_Pattern = HIGH;
  in_Backing = HIGH;
}
#endif
