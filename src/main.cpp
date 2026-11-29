#include <Arduino.h>
#include "pins.h"
#include "patch_cables.h"
#include "sequencer.h"
#include "analog_bass.h"
#include "ui_display.h"
#include "control_inputs.h"

static hw_timer_t *audioTimer = NULL;
volatile uint32_t debugPwmOut = 0;

void IRAM_ATTR onAudioTimer()
{
  module_ESP32_SequencerAndBacking();
  module_AnalogBass_Simulation();

  float masterOut = (cable_Bass_Final * 0.65) + (cable_Backing_Out * 0.55);
  if (masterOut > 1.0)
    masterOut = 1.0;
  if (masterOut < -1.0)
    masterOut = -1.0;

  uint32_t pwmOut = (uint32_t)((masterOut + 1.0) * 511.5);
  if (pwmOut > 1023)
    pwmOut = 1023;

  debugPwmOut = pwmOut;
  ledcWrite(PIN_AUDIO, pwmOut);
}

void setup()
{
  Serial.begin(115200);
  delay(2000); // Temps pour la reconnexion USB VMware
  Serial.println("1. Debut setup");

  initUI();
  Serial.println("2. UI OK");
  initControlInputs();
  Serial.println("3. Controls OK");

  // Configuration PWM Audio (compatible Arduino ESP32 Core v3)
  if (!ledcAttach(PIN_AUDIO, 44100, 10))
  {
    Serial.println("Erreur: impossible d'attacher le PWM audio a GPIO 7.");
    return;
  }
  ledcWrite(PIN_AUDIO, 512);
  Serial.println("4. PWM OK");

  // Configuration Timer Audio à 22 050 Hz (Core v3)
  audioTimer = timerBegin(1000000);
  if (audioTimer == NULL)
  {
    Serial.println("Erreur: impossible de creer le timer audio.");
    return;
  }

  Serial.print("SAMPLE_RATE = ");
  Serial.println(SAMPLE_RATE); // Vérifie que ce n'est pas 0 ou > 1000000 !

  timerAttachInterrupt(audioTimer, &onAudioTimer);
  timerAlarm(audioTimer, 1000000 / SAMPLE_RATE, true, 0);
  Serial.println("5. Timer lance !");
}

void loop()
{
  readControlInputs();
  updateControlsAndUI();

  // Affiche la valeur PWM envoyée sur la Pin 7 toutes les 100ms
  static unsigned long lastPrint = 0;
  if (millis() - lastPrint > 100)
  {
    lastPrint = millis();
    Serial.print("Valeur PWM Pin 7: ");
    Serial.println(debugPwmOut);
    Serial.print("Bass: ");
    Serial.print(cable_Bass_Final);
    Serial.print(" | Backing: ");
    Serial.print(cable_Backing_Out);
    Serial.print(" | PWM: ");
    Serial.println(debugPwmOut);
  }
  delay(10);
}
