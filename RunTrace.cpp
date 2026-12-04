#include "RunTrace.h"

#if defined(USBCON) && defined(USBD_USE_CDC)
#include <USBSerial.h>
#include <stdio.h>

namespace {
struct Sample {
  uint32_t us;
  uint8_t strengths[SENSOR_COUNT];
  int16_t left, right;
  FollowerMode mode;
};
constexpr unsigned capacity = 2048;
Sample samples[capacity];
unsigned next, count, remaining, cursor;
bool headerPending;
const char header[] = "us,q1,q2,q3,q4,q5,q6,q7,q8,mode,pwm_left,pwm_right\r\n";
}

void beginTrace() { SerialUSB.begin(); }

void startTrace() {
  next = count = remaining = 0;
  headerPending = false;
}

uint8_t *traceStrengths() { return samples[next].strengths; }

void recordTrace(uint32_t sampleUs, FollowerMode mode, WheelCommand applied) {
  Sample &s = samples[next];
  s.us = sampleUs;
  s.mode = mode;
  s.left = applied.left;
  s.right = applied.right;
  next = (next + 1) % capacity;
  if (count < capacity) ++count;
}

void serviceTraceDump() {
  if (SerialUSB.available() && SerialUSB.read() == 'd') {
    cursor = (next + capacity - count) % capacity;
    remaining = count;
    headerPending = true;
  }
  if (headerPending) {
    if (SerialUSB.availableForWrite() < int(sizeof(header) - 1)) return;
    SerialUSB.print(header);
    headerPending = false;
  }
  if (!remaining) return;
  const Sample &s = samples[cursor];
  const uint8_t *q = s.strengths;
  char row[64];
  const int length = snprintf(row, sizeof(row), "%lu,%u,%u,%u,%u,%u,%u,%u,%u,%u,%d,%d\r\n",
      (unsigned long)s.us, unsigned(q[0]), unsigned(q[1]), unsigned(q[2]), unsigned(q[3]),
      unsigned(q[4]), unsigned(q[5]), unsigned(q[6]), unsigned(q[7]), unsigned(s.mode),
      int(s.left), int(s.right));
  if (SerialUSB.availableForWrite() < length) return;
  SerialUSB.write(reinterpret_cast<const uint8_t *>(row), length);
  cursor = (cursor + 1) % capacity;
  --remaining;
}
#endif
