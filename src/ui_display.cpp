#include "ui_display.h"

#include "control_inputs.h"
#include "patch_cables.h"
#include "pins.h"

#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>

namespace
{
constexpr uint8_t OLED_ADDRESS = 0x3C;
constexpr unsigned long UI_REFRESH_INTERVAL_MS = 100;
constexpr int STEP_COUNT = 16;
constexpr int STEP_CELL_WIDTH = 6;
constexpr int STEP_CELL_SPACING = 2;
constexpr int STEP_INDICATOR_Y = SCREEN_HEIGHT - STEP_CELL_WIDTH;

Adafruit_SSD1306 oled(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
bool displayReady = false;
unsigned long lastRefreshAt = 0;

#if defined(NATIVE_TESTING)
unsigned int initUICalls = 0;
unsigned int updateUICalls = 0;
#endif

const char *patternName(int pattern)
{
  switch (pattern)
  {
  case 0:
    return "PATTERN 1";
  case 1:
    return "PATTERN 2";
  case 2:
    return "PATTERN 3";
  default:
    return "UNKNOWN";
  }
}

void drawStepIndicator(int step)
{
  for (int index = 0; index < STEP_COUNT; ++index)
  {
    const int x = index * (STEP_CELL_WIDTH + STEP_CELL_SPACING);
    oled.drawRect(x, STEP_INDICATOR_Y, STEP_CELL_WIDTH, STEP_CELL_WIDTH,
                  SSD1306_WHITE);
    if (index == step)
    {
      oled.fillRect(x, STEP_INDICATOR_Y, STEP_CELL_WIDTH, STEP_CELL_WIDTH,
                    SSD1306_WHITE);
    }
  }
}

void renderUI()
{
  const int pattern = currentPattern;
  const int step = currentStep;
  const bool backing = backingEnabled;
  const float drive = vca_Drive;
  const float decay = env_Decay;
  const float resonance = vcf_Reso;
  const float cutoff = vcf_Cutoff;
  const unsigned long samples = samplesPerStep;

  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);

  oled.setCursor(0, 0);
  oled.print("SONG: ");
  oled.print(patternName(pattern));
  oled.print(" /3");

  oled.setCursor(0, 9);
  oled.print("BACK: ");
  oled.print(backing ? "ON" : "OFF");
  oled.print("  STEP: ");
  if (step >= 0 && step < 10)
  {
    oled.print('0');
  }
  oled.print(step);

  oled.setCursor(0, 18);
  oled.print("DRV: ");
  oled.print(drive, 1);
  oled.setCursor(0, 26);
  oled.print("DEC: ");
  oled.print(decay, 4);
  oled.setCursor(0, 34);
  oled.print("RES: ");
  oled.print(resonance, 2);
  oled.setCursor(0, 42);
  oled.print("CUT: ");
  oled.print(cutoff, 2);
  oled.setCursor(0, 50);
  oled.print("BPM: ");
  if (samples == 0)
  {
    oled.print("---");
  }
  else
  {
    oled.print(static_cast<unsigned long>(SAMPLE_RATE) * 15UL / samples);
  }

  if (step >= 0 && step < STEP_COUNT)
  {
    drawStepIndicator(step);
  }
  oled.display();
}
}

void initUI()
{
#if defined(NATIVE_TESTING)
  ++initUICalls;
#endif

  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(400000);
  displayReady = oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS);
  lastRefreshAt = millis();

  if (!displayReady)
  {
    Serial.println("Info: OLED SSD1306 absent; interface desactivee.");
    return;
  }

  renderUI();
  lastRefreshAt = millis();
}

void updateControlsAndUI()
{
#if defined(NATIVE_TESTING)
  ++updateUICalls;
#endif

  if (!displayReady)
  {
    return;
  }

  const unsigned long now = millis();
  if (now - lastRefreshAt < UI_REFRESH_INTERVAL_MS)
  {
    return;
  }

  renderUI();
  lastRefreshAt = now;
}

#if defined(NATIVE_TESTING)
void ui_display_reset_state_for_test()
{
  initUICalls = 0;
  updateUICalls = 0;
  displayReady = false;
  lastRefreshAt = 0;
  NativeDisplay::reset();
  NativeWire::reset();
}

unsigned int ui_display_init_calls_for_test()
{
  return initUICalls;
}

unsigned int ui_display_update_calls_for_test()
{
  return updateUICalls;
}
#endif
