#include "Config.h"
#include "SensorSerial.h"

#if defined(USBCON) && defined(USBD_USE_CDC)
#include <stdio.h>

namespace {
constexpr char COMMAND[] = "sensor";
constexpr uint8_t COMMAND_LENGTH = sizeof(COMMAND) - 1;
constexpr uint32_t REPORT_PERIOD_MS = 100;
uint8_t matched;
bool invalid;
bool streaming;
uint32_t lastReportMs;
char reply[96];
size_t replyLength, replyOffset;

void captureSensors() {
  int raw[SENSOR_COUNT];
  for (int i = 0; i < SENSOR_COUNT; ++i) {
    raw[i] = analogRead(SENSOR_PINS[i]);
  }
  const int length = snprintf(reply, sizeof(reply),
      "sensor PA7=%d PA6=%d PA5=%d PA4=%d PA3=%d PA2=%d PA1=%d PA0=%d\r\n",
      raw[0], raw[1], raw[2], raw[3], raw[4], raw[5], raw[6], raw[7]);
  replyLength = length > 0 && size_t(length) < sizeof(reply) ? size_t(length) : 0;
  replyOffset = 0;
}
}

void beginSensorSerial() {
  SerialUSB.begin(115200);
}

void pollSensorSerial() {
  if (!SerialUSB.dtr()) {
    streaming = invalid = false;
    matched = 0;
    replyLength = replyOffset = 0;
    return;
  }

  const uint32_t now = millis();
  for (uint8_t i = 0; i < sizeof(COMMAND) + 1 && SerialUSB.available(); ++i) {
    const int ch = SerialUSB.read();
    if (ch == '\r' || ch == '\n') {
      if (!invalid && matched == COMMAND_LENGTH) {
        streaming = !streaming;
        if (streaming) lastReportMs = now - REPORT_PERIOD_MS;
      }
      matched = 0;
      invalid = false;
    } else if (matched < COMMAND_LENGTH && ch == COMMAND[matched]) {
      ++matched;
    } else {
      invalid = true;
    }
  }

  // Skip reports while the host is behind. Finish any partially sent row.
  const int room = SerialUSB.availableForWrite();
  if (room <= 0) return;
  if (replyOffset == replyLength && streaming && now - lastReportMs >= REPORT_PERIOD_MS) {
    captureSensors();
    lastReportMs = now;
  }
  if (replyOffset < replyLength) {
    const size_t bytes = min(replyLength - replyOffset, size_t(room));
    replyOffset += SerialUSB.write(reinterpret_cast<const uint8_t *>(reply + replyOffset), bytes);
  }
}

#else
void beginSensorSerial() {}
void pollSensorSerial() {}
#endif
