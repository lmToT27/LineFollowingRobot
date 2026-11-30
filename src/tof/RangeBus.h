#pragma once
#include <Arduino.h>

// Minimal synchronous I2C transport for the Pololu ranging drivers.
class RangeBus {
public:
  void begin();
  void beginTransmission(uint8_t address);
  void write(uint8_t value);
  uint8_t endTransmission();
  void requestFrom(uint8_t address, uint8_t count);
  uint8_t read();
  bool failed = false;
private:
  bool clockBit(bool releaseData);
  void start(uint8_t addressByte);
  void stop();
  uint8_t remaining = 0;
};
extern RangeBus rangeBus;
