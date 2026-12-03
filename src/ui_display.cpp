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
  constexpr unsigned long UI_REFRESH_INTERVAL_MS = 50;
  constexpr int SCOPE_SAMPLE_COUNT = 128;
  constexpr int SCOPE_CENTER_Y = 30;
  constexpr int SCOPE_AMPLITUDE = 18;
  constexpr int GAUGE_WIDTH = 22;
  constexpr int GAUGE_HEIGHT = 5;
  constexpr int GAUGE_INTERIOR_WIDTH = 20;
  constexpr uint16_t ADC_MAX_VALUE = 4095;

  Adafruit_SSD1306 oled(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
  bool displayReady = false;
  unsigned long lastRefreshAt = 0;
  int8_t displayedWave[SCOPE_SAMPLE_COUNT] = {};

#if defined(NATIVE_TESTING)
  unsigned int initUICalls = 0;
  unsigned int updateUICalls = 0;
#endif

  void drawScope()
  {
    for (int x = 0; x < SCOPE_SAMPLE_COUNT; x += 4)
      oled.drawPixel(x, SCOPE_CENTER_Y, SSD1306_WHITE);

    int previousY =
        SCOPE_CENTER_Y -
        (static_cast<int>(displayedWave[0]) * SCOPE_AMPLITUDE) / 127;
    for (int x = 1; x < SCOPE_SAMPLE_COUNT; ++x)
    {
      const int y =
          SCOPE_CENTER_Y -
          (static_cast<int>(displayedWave[x]) * SCOPE_AMPLITUDE) / 127;
      oled.drawLine(x - 1, previousY, x, y, SSD1306_WHITE);
      previousY = y;
    }
  }

  void drawPotGauges()
  {
    const int readings[5] = {
        in_Drive, in_Decay, in_Reso, in_Cutoff, in_Tempo};
    const char *labels[5] = {"DRV", "DEC", "RES", "CUT", "BPM"};

    for (uint8_t index = 0; index < 5; ++index)
    {
      const int x = (index * 25) + 1;
      oled.setCursor(x, 51);
      oled.print(labels[index]);
      oled.drawRect(x, 59, GAUGE_WIDTH, GAUGE_HEIGHT, SSD1306_WHITE);

      if (controlPotIsActive(index))
      {
        int reading = readings[index];
        if (reading < 0)
          reading = 0;
        else if (reading > ADC_MAX_VALUE)
          reading = ADC_MAX_VALUE;
        const int fillWidth =
            (reading * GAUGE_INTERIOR_WIDTH) / ADC_MAX_VALUE;
        if (fillWidth > 0)
          oled.fillRect(x + 1, 60, fillWidth, 3, SSD1306_WHITE);
      }
    }
  }

  void renderUI()
  {
    const int pattern = currentPattern;
    const bool backing = backingEnabled;
    const uint8_t mode = bassMode;
    const unsigned long samples = samplesPerStep;
    const bool newScopeFrame = scopeFrameReady;

    if (newScopeFrame)
    {
      for (int index = 0; index < SCOPE_SAMPLE_COUNT; ++index)
        displayedWave[index] = scopeCapture[index];
    }

    oled.clearDisplay();
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);

    oled.setCursor(0, 0);
    oled.print('P');
    if (pattern >= 0 && pattern < 3)
      oled.print(pattern + 1);
    else
      oled.print('?');
    oled.print(' ');
    if (mode == BASS_MODE_PUNCH)
      oled.print("PCH");
    else if (mode == BASS_MODE_ACID)
      oled.print("ACD");
    else if (mode == BASS_MODE_ORGAN)
      oled.print("ORG");
    else
      oled.print("???");
    oled.print(' ');
    if (samples == 0)
      oled.print("---");
    else
      oled.print(static_cast<unsigned long>(SAMPLE_RATE) * 15UL / samples);
    oled.print(" BPM ");
    oled.print(backing ? "FULL" : "SOLO");
    if (grooveEnabled)
      oled.print(" G");

    drawScope();
    drawPotGauges();
    oled.display();

    if (newScopeFrame)
      acknowledgeScopeCapture();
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
    return;

  const unsigned long now = millis();
  if (now - lastRefreshAt < UI_REFRESH_INTERVAL_MS)
    return;

  renderUI();
  lastRefreshAt = now;
}

#if defined(NATIVE_TESTING)
void ui_display_reset_state_for_test()
{
  initUICalls = 0;
  updateUICalls = 0;
  displayReady = false;
  for (int index = 0; index < SCOPE_SAMPLE_COUNT; ++index)
    displayedWave[index] = 0;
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
