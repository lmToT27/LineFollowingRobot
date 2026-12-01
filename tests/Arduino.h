#pragma once
// Minimal Arduino shim for host-side controller tests; never used by firmware.
#include <stdint.h>
#include <stdlib.h>
#include <algorithm>
#include <string>
using std::min;
using std::max;
template <typename T> T constrain(T x, T lo, T hi) {
  return x < lo ? lo : (x > hi ? hi : x);
}
enum { PA0, PA1, PA2, PA3, PA4, PA5, PA6, PA7, PA8, PA9, PA10, PA11,
       PB8, PB9, PB10, PB12, PB13, PB14, PB15, PB7, PC13 };
enum { LOW, HIGH, OUTPUT, INPUT_ANALOG, INPUT_PULLUP };
extern int testPwm[32];
extern int testAdc[32];
extern uint32_t testMillis;
extern uint32_t testMicros;
inline int *testDigitalPins() { static int pins[32]; return pins; }
inline void digitalWrite(int pin, int value) { testDigitalPins()[pin] = value; }
inline int digitalRead(int pin) { return testDigitalPins()[pin]; }
inline void pinMode(int, int) {}
inline void analogWriteFrequency(uint32_t) {}
inline void analogWrite(int pin, int value) { testPwm[pin] = value; }
inline int analogRead(int pin) { return testAdc[pin]; }
inline uint32_t millis() { return testMillis; }
inline uint32_t micros() { return testMicros; }
inline void analogReadResolution(int) {}
inline void analogWriteResolution(int) {}
struct TestSerial {
  bool connected = true;
  int room = 128;
  size_t biggestWrite = 0;
  std::string input, output;
  void begin(int) {}
  explicit operator bool() const { return connected; }
  int available() const { return int(input.size()); }
  int read() { const char ch = input[0]; input.erase(0, 1); return ch; }
  int availableForWrite() const { return room; }
  size_t write(const uint8_t *data, size_t count) {
    if (count > size_t(room)) abort();
    biggestWrite = max(biggestWrite, count);
    output.append(reinterpret_cast<const char *>(data), count);
    return count;
  }
};
extern TestSerial Serial;
