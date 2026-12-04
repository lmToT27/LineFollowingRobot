#include "RunTrace.h"

#if defined(USBCON) && defined(USBD_USE_CDC)
#include <USBSerial.h>
#include <stdio.h>
#include <string.h>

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

struct SensorSample {
  uint32_t ms;
  LineMode mode;
  bool sw1On, ledOn;
  uint8_t missing;
  uint16_t raw[SENSOR_COUNT], spans[SENSOR_COUNT];
};
constexpr unsigned sensorCapacity = 128;
constexpr uint32_t sensorPeriodMs = 100;
SensorSample sensorHistory[sensorCapacity];
unsigned sensorNext, sensorCount;
uint32_t lastSensorMs;
LineMode lastMode = LineMode::Off;
enum class Output { Live, CalibrationDump, RunDump, Quiet };
Output output = Output::Live;
bool connected;
const char sensorHeader[] = "ms,sw1_on,state,led_on,missing,q1,q2,q3,q4,q5,q6,q7,q8,span1,span2,span3,span4,span5,span6,span7,span8\r\n";

bool sendLine(const char *line) {
  const size_t length = strlen(line);
  if (SerialUSB.availableForWrite() < int(length)) return false;
  return SerialUSB.write(reinterpret_cast<const uint8_t *>(line), length) == length;
}

bool sendSensorSample(const SensorSample &s) {
  const char *state = s.mode == LineMode::Calibrating ? "CAL" :
                      s.mode == LineMode::Ready ? "READY" : "OFF";
  const uint16_t *q = s.raw, *v = s.spans;
  char row[112]; // At most 107 bytes for a 32-bit time and sixteen 12-bit values.
  snprintf(row, sizeof(row),
      "%lu,%d,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\r\n",
      (unsigned long)s.ms, s.sw1On, state, s.ledOn, s.missing,
      q[0], q[1], q[2], q[3], q[4], q[5], q[6], q[7],
      v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
  return sendLine(row);
}
}

void beginTrace() { SerialUSB.begin(); }

void startTrace() {
  next = count = remaining = 0;
  headerPending = true;
  output = Output::Live;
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

static bool sendRunSample() {
  const Sample &s = samples[cursor];
  const uint8_t *q = s.strengths;
  char row[64];
  const int length = snprintf(row, sizeof(row), "%lu,%u,%u,%u,%u,%u,%u,%u,%u,%u,%d,%d\r\n",
      (unsigned long)s.us, unsigned(q[0]), unsigned(q[1]), unsigned(q[2]), unsigned(q[3]),
      unsigned(q[4]), unsigned(q[5]), unsigned(q[6]), unsigned(q[7]), unsigned(s.mode),
      int(s.left), int(s.right));
  return length > 0 && sendLine(row);
}

void serviceTrace(uint32_t ms, LineMode mode, bool ledOn) {
  const bool open = SerialUSB.dtr();
  if (connected != open) {
    connected = open;
    output = Output::Live;
    headerPending = true;
  }
  if (open && SerialUSB.available()) {
    const int cmd = SerialUSB.read();
    if (cmd == 'c' || cmd == 'd') {
      const bool calibration = cmd == 'c';
      output = calibration ? Output::CalibrationDump : Output::RunDump;
      const unsigned size = calibration ? sensorCapacity : capacity;
      remaining = calibration ? sensorCount : count;
      cursor = ((calibration ? sensorNext : next) + size - remaining) % size;
      headerPending = true;
    } else if (cmd == 's') {
      output = Output::Live;
      headerPending = true;
    }
  }
  if (open && headerPending && sendLine(output == Output::RunDump ? header : sensorHeader)) {
    headerPending = false;
  }

  if (mode != lastMode || ms - lastSensorMs >= sensorPeriodMs) {
    const bool save = mode == LineMode::Calibrating || lastMode == LineMode::Calibrating;
    lastMode = mode;
    lastSensorMs = ms;
    const bool live = open && output == Output::Live && !headerPending;
    if (live || (save && output != Output::CalibrationDump)) {
      SensorSample s{};
      s.ms = ms;
      s.mode = mode;
      s.sw1On = digitalRead(LINE_SWITCH_PIN) == LOW;
      s.ledOn = ledOn;
      s.missing = mode == LineMode::Calibrating ? missingCalibrationSensor() : 0;
      readSensorDiagnostics(mode, s.raw, s.spans);
      if (save) {
        sensorHistory[sensorNext] = s;
        sensorNext = (sensorNext + 1) % sensorCapacity;
        if (sensorCount < sensorCapacity) ++sensorCount;
      }
      if (live) sendSensorSample(s);
    }
  }
  if (!open || headerPending || output == Output::Live || output == Output::Quiet) return;
  if (remaining) {
    const bool calibration = output == Output::CalibrationDump;
    if (!(calibration ? sendSensorSample(sensorHistory[cursor]) : sendRunSample())) return;
    cursor = (cursor + 1) % (calibration ? sensorCapacity : capacity);
    --remaining;
  }
  if (!remaining) output = Output::Quiet;
}
#endif
