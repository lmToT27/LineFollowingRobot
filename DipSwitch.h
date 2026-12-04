#pragma once
#include <Arduino.h>

class DipSwitch {
public:
  explicit DipSwitch(int pin) : pin(pin) {}
  void begin() {
    pinMode(pin, INPUT_PULLUP);
    candidate = digitalRead(pin) == LOW;
    changedAt = millis();
  }
  bool update(uint32_t now) {
    const bool sample = digitalRead(pin) == LOW;
    if (sample != candidate) {
      candidate = sample;
      changedAt = now;
    }
    if (now - changedAt >= debounceMs) on = candidate;
    return on;
  }
  bool offConfirmed(uint32_t now) const {
    return !candidate && now - changedAt >= debounceMs;
  }
private:
  static constexpr uint32_t debounceMs = 20;
  int pin;
  bool on = false;
  bool candidate = false;
  uint32_t changedAt = 0;
};
