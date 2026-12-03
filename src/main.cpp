#include <Arduino.h>
#include <driver/ledc.h>
#if defined(ARDUINO_ARCH_ESP32)
#include <soc/ledc_reg.h>
#endif

#include "audio_output.h"
#include "pins.h"
#include "patch_cables.h"
#include "sequencer.h"
#include "analog_bass.h"
#include "ui_display.h"
#include "control_inputs.h"

static hw_timer_t *audioTimer = nullptr;
volatile uint32_t debugPwmOut = 0;
volatile uint32_t audioPwmErrorCount = 0;
volatile int8_t scopeCapture[128] = {};
volatile bool scopeFrameReady = false;
volatile ScopeCaptureState scopeCaptureState =
    ScopeCaptureState::WAITING_TRIGGER;

constexpr ledc_mode_t AUDIO_PWM_MODE = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t AUDIO_PWM_TIMER = LEDC_TIMER_0;
constexpr ledc_channel_t AUDIO_PWM_CHANNEL = LEDC_CHANNEL_0;
constexpr uint32_t AUDIO_PWM_FREQUENCY = 78125;
constexpr uint32_t AUDIO_PWM_MAX_DUTY = 1023;
constexpr uint8_t SCOPE_DECIMATION = 2;  // 128 points * 2 = 256 ticks (~23,2 ms à 11 025 Hz -> 1 cycle complet de sub)
constexpr uint16_t SCOPE_GATE_DELAY = 5; // ~4,5 ms de délai après le Gate pour laisser passer le transitoire d'attaque

uint8_t scopeSampleDivider = 0;
uint16_t scopeGateDelayCounter = 0;
bool scopeArmedByGate = false;
bool previousBassGate = false;
float previousSubOut = -1.0f;
uint8_t scopeCaptureIndex = 0;

void IRAM_ATTR updateScopeCapture(float currentSample)
{
  const bool currentGate = cable_Bass_Gate;
  const float currentSub = cable_Bass_Sub;

  // 1. Détection d'une nouvelle note (front montant du Gate)
  if (currentGate && !previousBassGate)
  {
    scopeGateDelayCounter = SCOPE_GATE_DELAY;
    scopeArmedByGate = true;
  }
  previousBassGate = currentGate;

  // 2. Compte à rebours de 4,5 ms pour éviter le décalage vertical du tout début de note
  if (scopeGateDelayCounter > 0)
  {
    --scopeGateDelayCounter;
    previousSubOut = currentSub;
    return;
  }

  // 3. Sous-échantillonnage (1 échantillon sur 2)
  ++scopeSampleDivider;
  if (scopeSampleDivider < SCOPE_DECIMATION)
  {
    previousSubOut = currentSub;
    return;
  }
  scopeSampleDivider = 0;

  const ScopeCaptureState state = scopeCaptureState;
  if (state == ScopeCaptureState::READY)
  {
    previousSubOut = currentSub;
    return;
  }

  if (state == ScopeCaptureState::WAITING_TRIGGER)
  {
    // Déclenchement propre sur le début d'un cycle du Sub-oscillateur (-1 -> +1)
    const bool subRisingEdge = (previousSubOut <= 0.0f && currentSub > 0.0f);
    if (scopeArmedByGate && subRisingEdge)
    {
      scopeCapture[0] = static_cast<int8_t>(currentSample * 127.0f);
      scopeCaptureIndex = 1;
      scopeCaptureState = ScopeCaptureState::CAPTURING;
      scopeArmedByGate = false;
    }
  }
  else // ScopeCaptureState::CAPTURING
  {
    scopeCapture[scopeCaptureIndex] = static_cast<int8_t>(currentSample * 127.0f);
    ++scopeCaptureIndex;
    if (scopeCaptureIndex == 128)
    {
      scopeCaptureState = ScopeCaptureState::READY;
      scopeFrameReady = true;
    }
  }

  previousSubOut = currentSub;
}

uint32_t IRAM_ATTR mixAudioToPwm(float bass, float backing)
{
  float mixed = (bass * 0.66f) + (backing * 0.26f);
  if (mixed != mixed)
  {
    return 512;
  }

  const bool negative = mixed < 0.0f;
  const float magnitude = negative ? -mixed : mixed;

  float limited = magnitude;
  if (magnitude > 0.8f)
  {
    if (magnitude >= 1.0f)
    {
      limited = 0.9f;
    }
    else
    {
      const float over = magnitude - 0.8f;
      limited = 0.8f + over - (over * over * 2.5f);
    }
  }

  mixed = negative ? -limited : limited;
  return static_cast<uint32_t>((mixed + 1.0f) * 511.5f);
}

uint32_t IRAM_ATTR processAudioSample()
{
  module_ESP32_SequencerAndBacking();
  module_AnalogBass_Simulation();
  const float bassSample = cable_Bass_Final;
  const float backingSample = cable_Backing_Out;
  updateScopeCapture(bassSample);
  return mixAudioToPwm(bassSample, backingSample);
}

void acknowledgeScopeCapture()
{
  if (scopeCaptureState != ScopeCaptureState::READY)
    return;

  scopeFrameReady = false;
  scopeCaptureIndex = 0;
  scopeSampleDivider = 0;
  scopeCaptureState = ScopeCaptureState::WAITING_TRIGGER;
}

void IRAM_ATTR onAudioTimer()
{
  const uint32_t pwmOut = processAudioSample();
  debugPwmOut = pwmOut;

#if defined(ARDUINO_ARCH_ESP32)
  // Écriture directe dans les registres matériels Low-Speed du canal 0 de l'ESP32-C3.
  REG_WRITE(LEDC_LSCH0_DUTY_REG, pwmOut << 4);
  REG_SET_BIT(LEDC_LSCH0_CONF1_REG, LEDC_DUTY_START_LSCH0);
  REG_SET_BIT(LEDC_LSCH0_CONF0_REG, LEDC_PARA_UP_LSCH0);
#else
  if (ledc_set_duty(AUDIO_PWM_MODE, AUDIO_PWM_CHANNEL, pwmOut) != ESP_OK)
  {
    audioPwmErrorCount = audioPwmErrorCount + 1U;
    return;
  }
  if (ledc_update_duty(AUDIO_PWM_MODE, AUDIO_PWM_CHANNEL) != ESP_OK)
  {
    audioPwmErrorCount = audioPwmErrorCount + 1U;
  }
#endif
}

static bool configureAudioPwm()
{
  ledc_timer_config_t timerConfig = {};
  timerConfig.speed_mode = AUDIO_PWM_MODE;
  timerConfig.duty_resolution = LEDC_TIMER_10_BIT;
  timerConfig.timer_num = AUDIO_PWM_TIMER;
  timerConfig.freq_hz = AUDIO_PWM_FREQUENCY;
  timerConfig.clk_cfg = LEDC_USE_APB_CLK;

  if (ledc_timer_config(&timerConfig) != ESP_OK)
  {
    Serial.println("Erreur: impossible de configurer le timer LEDC.");
    return false;
  }

  ledc_channel_config_t channelConfig = {};
  channelConfig.gpio_num = PIN_AUDIO;
  channelConfig.speed_mode = AUDIO_PWM_MODE;
  channelConfig.channel = AUDIO_PWM_CHANNEL;
  channelConfig.intr_type = LEDC_INTR_DISABLE;
  channelConfig.timer_sel = AUDIO_PWM_TIMER;
  channelConfig.duty = 512;
  channelConfig.hpoint = 0;
  channelConfig.sleep_mode = LEDC_SLEEP_MODE_NO_ALIVE_NO_PD;

  if (ledc_channel_config(&channelConfig) != ESP_OK)
  {
    Serial.println("Erreur: impossible de configurer le canal PWM audio.");
    return false;
  }

  debugPwmOut = channelConfig.duty;
  return true;
}

void setup()
{
  // pinMode(8, OUTPUT);
  audioPwmErrorCount = 0;
  // Serial.begin(115200);
  // delay(2000); // Temps pour la reconnexion USB VMware
  // Serial.println("1. Debut setup");

  initUI();
  // Serial.println("2. UI OK");
  initControlInputs();
  // Serial.println("3. Controls OK");

  if (!configureAudioPwm())
  {
    return;
  }
  // Serial.println("4. PWM 78.125 kHz / 10 bits OK");

  // 20 MHz gives about 1814 timer ticks per sample at 11 025 Hz.
  audioTimer = timerBegin(20000000);
  if (audioTimer == nullptr)
  {
    // Serial.println("Erreur: impossible de creer le timer audio.");
    return;
  }

  // Serial.print("SAMPLE_RATE = ");
  // Serial.println(SAMPLE_RATE);

  timerAttachInterrupt(audioTimer, &onAudioTimer);
  timerAlarm(audioTimer, 20000000 / SAMPLE_RATE, true, 0);
  // Serial.println("5. Timer lance !");
}

void loop()
{
  // digitalWrite(8, (millis() / 250) % 2);
  readControlInputs();
  updateControlsAndUI();

  // The bundled Arduino SDK has this option disabled; its LEDC calls must be
  // rebuilt with CONFIG_LEDC_CTRL_FUNC_IN_IRAM for cache-off ISR safety.
  // static unsigned long lastPrint = 0;
  // const unsigned long now = millis();
  // if (now - lastPrint >= 500)
  // {
  //   lastPrint = now;
  //   Serial.print("Valeur PWM Pin 7: ");
  //   Serial.println(debugPwmOut);
  //   Serial.print("Bass: ");
  //   Serial.print(cable_Bass_Final);
  //   Serial.print(" | Backing: ");
  //   Serial.print(cable_Backing_Out);
  //   Serial.print(" | PWM: ");
  //   Serial.println(debugPwmOut);
  //   Serial.print(" | in_Drive: ");
  //   Serial.print(in_Drive);
  //   if (audioPwmErrorCount != 0)
  //   {
  //     Serial.print("Erreurs LEDC ISR: ");
  //     Serial.println(audioPwmErrorCount);
  //   }
  // }
  // delay(10);
}

#if defined(NATIVE_TESTING)
void scope_reset_state_for_test()
{
  for (uint8_t index = 0; index < 128; ++index)
    scopeCapture[index] = 0;
  scopeCaptureIndex = 0;
  scopeSampleDivider = 0;
  previousScopeSample = 0.0f;
  scopeCaptureState = ScopeCaptureState::WAITING_TRIGGER;
  scopeFrameReady = false;
}

void scope_capture_sample_for_test(float sample, float envelope)
{
  updateScopeCapture(sample, envelope);
}
#endif
