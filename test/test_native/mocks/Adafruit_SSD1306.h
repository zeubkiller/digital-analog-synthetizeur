#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>

#include <Wire.h>

constexpr uint8_t SSD1306_SWITCHCAPVCC = 0x02;
constexpr uint16_t SSD1306_WHITE = 1;

namespace NativeDisplay
{
extern bool beginResult;
extern uint32_t beginCalls;
extern uint8_t beginAddress;
extern uint32_t displayCalls;
extern uint32_t drawRectCalls;
extern uint32_t fillRectCalls;
extern int lastFillX;
extern char text[512];
extern uint32_t textLength;
void reset();
void append(const char *value);
}

class Adafruit_SSD1306
{
public:
  Adafruit_SSD1306(uint8_t, uint8_t, TwoWire *, int8_t) {}

  bool begin(uint8_t, uint8_t address)
  {
    ++NativeDisplay::beginCalls;
    NativeDisplay::beginAddress = address;
    return NativeDisplay::beginResult;
  }

  void clearDisplay()
  {
    NativeDisplay::textLength = 0;
    NativeDisplay::text[0] = '\0';
  }

  void setTextSize(uint8_t) {}
  void setTextColor(uint16_t) {}
  void setCursor(int16_t, int16_t) {}
  void drawRect(int16_t, int16_t, int16_t, int16_t, uint16_t)
  {
    ++NativeDisplay::drawRectCalls;
  }
  void fillRect(int16_t x, int16_t, int16_t, int16_t, uint16_t)
  {
    ++NativeDisplay::fillRectCalls;
    NativeDisplay::lastFillX = x;
  }
  void display()
  {
    ++NativeDisplay::displayCalls;
  }

  void print(const char *value)
  {
    NativeDisplay::append(value);
  }

  void print(char value)
  {
    char text[2] = {value, '\0'};
    NativeDisplay::append(text);
  }

  void print(int value)
  {
    char text[16];
    std::snprintf(text, sizeof(text), "%d", value);
    NativeDisplay::append(text);
  }

  void print(unsigned long value)
  {
    char text[24];
    std::snprintf(text, sizeof(text), "%lu", value);
    NativeDisplay::append(text);
  }

  void print(float value, int digits)
  {
    char text[32];
    std::snprintf(text, sizeof(text), "%.*f", digits, static_cast<double>(value));
    NativeDisplay::append(text);
  }
};
