#pragma once

#include <cstdint>

namespace NativeWire
{
extern uint32_t beginCalls;
extern int sdaPin;
extern int sclPin;
extern uint32_t clockFrequency;
void reset();
}

class TwoWire
{
public:
  void begin(int sda, int scl)
  {
    ++NativeWire::beginCalls;
    NativeWire::sdaPin = sda;
    NativeWire::sclPin = scl;
  }

  void setClock(uint32_t frequency)
  {
    NativeWire::clockFrequency = frequency;
  }
};

extern TwoWire Wire;
