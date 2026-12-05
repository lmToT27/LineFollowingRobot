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
constexpr char sensorCommand[] = "sensor";
constexpr uint32_t sensorPeriodMs = 100;
uint8_t commandMatched;
bool commandInvalid, sensorStreaming;
uint32_t lastSensorMs;
char sensorRow[96];
size_t sensorLength, sensorOffset;

void queueSensorRow() {
  uint16_t raw[SENSOR_COUNT];
  readRawLineSensors(raw);
  // The row contains at most eight labels and eight 12-bit ADC values.
  sensorLength = snprintf(sensorRow, sizeof(sensorRow), "sensor");
  for (int i = 0; i < SENSOR_COUNT; ++i) {
    if (SENSOR_ENABLED[i]) {
      sensorLength += snprintf(sensorRow + sensorLength, sizeof(sensorRow) - sensorLength,
                               " D%d=%u", i + 1, unsigned(raw[i]));
    }
  }
  sensorRow[sensorLength++] = '\r';
  sensorRow[sensorLength++] = '\n';
}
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

void serviceTraceSerial(uint32_t nowMs, bool allowDump) {
  if (!SerialUSB.dtr()) {
    commandMatched = 0;
    commandInvalid = sensorStreaming = false;
    sensorLength = sensorOffset = 0;
    return;
  }
  for (unsigned i = 0; i < sizeof(sensorCommand) + 1 && SerialUSB.available(); ++i) {
    const int ch = SerialUSB.read();
    if (ch == '\n' || ch == '\r') {
      if (!commandInvalid && commandMatched == sizeof(sensorCommand) - 1) {
        sensorStreaming = !sensorStreaming;
        if (sensorStreaming) {
          lastSensorMs = nowMs - sensorPeriodMs;
          remaining = 0;
          headerPending = false;
        }
      }
      commandMatched = 0;
      commandInvalid = false;
    } else if (ch == 'd' && commandMatched == 0 && !commandInvalid && allowDump) {
      sensorStreaming = false;
      cursor = (next + capacity - count) % capacity;
      remaining = count;
      headerPending = true;
    } else if (commandMatched < sizeof(sensorCommand) - 1 && ch == sensorCommand[commandMatched]) {
      ++commandMatched;
    } else {
      commandInvalid = true;
    }
  }

  const int room = SerialUSB.availableForWrite();
  if (room <= 0) return;
  if (sensorOffset == sensorLength && sensorStreaming && nowMs - lastSensorMs >= sensorPeriodMs) {
    sensorOffset = 0;
    queueSensorRow();
    lastSensorMs = nowMs;
  }
  if (sensorOffset < sensorLength) {
    const size_t bytes = min(sensorLength - sensorOffset, size_t(room));
    sensorOffset += SerialUSB.write(reinterpret_cast<const uint8_t *>(sensorRow + sensorOffset), bytes);
    return;
  }
  if (!allowDump) return;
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
