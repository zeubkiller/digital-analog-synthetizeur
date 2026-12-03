#include <Arduino.h>
#include <cstdlib>
#include "control_inputs.h"
#include "patch_cables.h"
#include "pins.h"

namespace
{
  constexpr uint16_t ADC_MAX_VALUE = 4095;
  constexpr int POT_ACTIVATION_DELTA = 30;
  constexpr float POT_FILTER_ALPHA = 0.2f;
  constexpr unsigned long MIN_TEMPO_BPM = 100UL;
  constexpr unsigned long MAX_TEMPO_BPM = 190UL;
  constexpr unsigned long BUTTON_DEBOUNCE_MS = 30;
  constexpr unsigned long LONG_PRESS_MS = 600;

  const uint8_t potPins[] = {
      POT_DRIVE,
      POT_DECAY,
      POT_RESO,
      POT_CUTOFF,
      POT_TEMPO};

  int potBaselines[5] = {};
  bool potControlsActive[5] = {};
  float filteredPotReadings[5] = {};
  bool potFiltersInitialized[5] = {};

  struct ButtonState
  {
    int lastReading = HIGH;
    int stableState = HIGH;
    unsigned long changedAt = 0;
    unsigned long pressedAt = 0;
    bool longPressTriggered = false;
  };

  enum class ButtonEvent : uint8_t
  {
    NONE,
    SHORT_PRESS,
    LONG_PRESS
  };

  ButtonState patternButton;
  ButtonState backingButton;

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

  float filterPotReading(uint8_t index, int reading)
  {
    const float value = static_cast<float>(reading);
    if (!potFiltersInitialized[index])
    {
      filteredPotReadings[index] = value;
      potFiltersInitialized[index] = true;
    }
    else
    {
      filteredPotReadings[index] +=
          POT_FILTER_ALPHA * (value - filteredPotReadings[index]);
    }

    return filteredPotReadings[index];
  }

  void initializeButton(ButtonState &button, int reading, unsigned long now)
  {
    button.lastReading = reading;
    button.stableState = reading;
    button.changedAt = now;
    button.pressedAt = reading == LOW ? now : 0;
    button.longPressTriggered = false;
  }

  ButtonEvent updateButton(ButtonState &button, int reading, unsigned long now)
  {
    if (reading != button.lastReading)
    {
      button.lastReading = reading;
      button.changedAt = now;
    }

    if (button.lastReading != button.stableState &&
        now - button.changedAt >= BUTTON_DEBOUNCE_MS)
    {
      button.stableState = button.lastReading;
      if (button.stableState == LOW)
      {
        button.pressedAt = button.changedAt;
        button.longPressTriggered = false;
      }
      else if (!button.longPressTriggered &&
               button.changedAt - button.pressedAt < LONG_PRESS_MS)
      {
        return ButtonEvent::SHORT_PRESS;
      }
    }

    if (button.stableState == LOW && !button.longPressTriggered &&
        now - button.pressedAt >= LONG_PRESS_MS)
    {
      button.longPressTriggered = true;
      return ButtonEvent::LONG_PRESS;
    }

    return ButtonEvent::NONE;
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
    pinMode(potPins[i], INPUT);
    potBaselines[i] = analogRead(potPins[i]);
    potControlsActive[i] = false;
    filteredPotReadings[i] = 0.0f;
    potFiltersInitialized[i] = false;
  }

  pinMode(BTN_PATTERN, INPUT_PULLUP);
  pinMode(BTN_BACKING, INPUT_PULLUP);

  const unsigned long now = millis();
  initializeButton(patternButton, digitalRead(BTN_PATTERN), now);
  initializeButton(backingButton, digitalRead(BTN_BACKING), now);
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
  {
    const float normalizedDrive =
        filterPotReading(0, in_Drive) / ADC_MAX_VALUE;
    const float drive = 0.8f + (normalizedDrive * 4.7f);
    vca_Drive = drive;
    vca_Makeup = 1.0f - (normalizedDrive * 0.2f);
  }

  if (potIsActive(1, in_Decay))
  {
    const float decayReading = filterPotReading(1, in_Decay);
    const float decay = 0.985f + (decayReading / ADC_MAX_VALUE) * 0.0142f;
    env_Decay = decay > 0.9992f ? 0.9992f : decay;
  }

  if (potIsActive(2, in_Reso))
  {
    const float resonanceReading = filterPotReading(2, in_Reso);
    vcf_Reso = (resonanceReading / ADC_MAX_VALUE) * 0.92f;
  }

  if (potIsActive(3, in_Cutoff))
  {
    const float cutoffReading = filterPotReading(3, in_Cutoff);
    const float normalizedCutoff = cutoffReading / ADC_MAX_VALUE;
    vcf_Cutoff = 0.01f + (normalizedCutoff * normalizedCutoff) * 0.82f;
  }

  if (potIsActive(4, in_Tempo))
  {
    const float tempoReading = filterPotReading(4, in_Tempo);
    const float normalizedTempo = tempoReading / ADC_MAX_VALUE;
    const unsigned long tempoBpm =
        MIN_TEMPO_BPM +
        static_cast<unsigned long>(normalizedTempo *
                                       (MAX_TEMPO_BPM - MIN_TEMPO_BPM) +
                                   0.5f);
    samplesPerStep =
        (static_cast<unsigned long>(SAMPLE_RATE) * 60UL) / (tempoBpm * 4UL);
  }

  const unsigned long now = millis();
  const ButtonEvent patternEvent =
      updateButton(patternButton, in_Pattern, now);
  if (patternEvent == ButtonEvent::SHORT_PRESS)
  {
    const int pattern = currentPattern;
    currentPattern = (pattern + 1) % 3;
  }
  else if (patternEvent == ButtonEvent::LONG_PRESS)
  {
    const uint8_t mode = bassMode;
    bassMode = static_cast<uint8_t>((mode + 1U) % 3U);
  }

  const ButtonEvent backingEvent =
      updateButton(backingButton, in_Backing, now);
  if (backingEvent == ButtonEvent::SHORT_PRESS)
  {
    const bool nextBackingState = !backingEnabled;
    backingEnabled = nextBackingState;
    patch_Bass_Solo = !nextBackingState;
  }
  else if (backingEvent == ButtonEvent::LONG_PRESS)
  {
    const bool nextGrooveState = !grooveEnabled;
    grooveEnabled = nextGrooveState;
  }
}

bool controlPotIsActive(uint8_t index)
{
  return index < 5 && potControlsActive[index];
}

#if defined(NATIVE_TESTING)
void control_inputs_reset_state_for_test()
{
  for (uint8_t i = 0; i < 5; ++i)
  {
    potBaselines[i] = 0;
    potControlsActive[i] = false;
    filteredPotReadings[i] = 0.0f;
    potFiltersInitialized[i] = false;
  }
  patternButton = ButtonState{};
  backingButton = ButtonState{};
  in_Drive = 0;
  in_Decay = 0;
  in_Reso = 0;
  in_Cutoff = 0;
  in_Tempo = 0;
  in_Pattern = HIGH;
  in_Backing = HIGH;
}
#endif
