#include "RangeBus.h"
#include "../../Config.h"

RangeBus rangeBus;
namespace {
constexpr int SDA_PIN = TOF_SDA_PIN;
constexpr int SCL_PIN = TOF_SCL_PIN;
void settle() { delayMicroseconds(2); }
bool raiseClock() {
  digitalWrite(SCL_PIN, HIGH);
  const uint32_t start = micros();
  while (!digitalRead(SCL_PIN)) {
    if (micros() - start >= 500) return false;
  }
  return true;
}
}

void RangeBus::begin() {
  pinMode(SDA_PIN, OUTPUT_OPEN_DRAIN);
  pinMode(SCL_PIN, OUTPUT_OPEN_DRAIN);
  digitalWrite(SDA_PIN, HIGH);
  digitalWrite(SCL_PIN, HIGH);
  settle();

  // Release a slave left holding SDA low across an MCU reset.
  if (!digitalRead(SDA_PIN)) {
    for (int i = 0; i < 9 && !digitalRead(SDA_PIN); ++i) {
      digitalWrite(SCL_PIN, LOW);
      settle();
      if (!raiseClock()) break;
      settle();
    }
    stop();
  }
  failed = false;
}

bool RangeBus::clockBit(bool releaseData) {
  if (failed) return true;
  digitalWrite(SDA_PIN, releaseData ? HIGH : LOW);
  settle();
  if (!raiseClock()) {
    failed = true;
    digitalWrite(SCL_PIN, LOW);
    return true;
  }
  settle();
  bool value = digitalRead(SDA_PIN);
  digitalWrite(SCL_PIN, LOW);
  return value;
}

void RangeBus::start(uint8_t addressByte) {
  if (failed) return;
  digitalWrite(SDA_PIN, HIGH);
  if (!raiseClock()) { failed = true; return; }
  settle();
  if (!digitalRead(SDA_PIN)) { failed = true; return; }
  digitalWrite(SDA_PIN, LOW);
  settle();
  digitalWrite(SCL_PIN, LOW);
  write(addressByte);
}

void RangeBus::stop() {
  digitalWrite(SDA_PIN, LOW);
  settle();
  if (!raiseClock()) failed = true;
  settle();
  digitalWrite(SDA_PIN, HIGH);
  settle();
}

void RangeBus::beginTransmission(uint8_t address) { start(address << 1); }

void RangeBus::write(uint8_t value) {
  if (failed) return;
  for (uint8_t mask = 0x80; mask; mask >>= 1) clockBit(value & mask);
  if (clockBit(true)) failed = true;
}

uint8_t RangeBus::endTransmission() {
  stop();
  return failed ? 4 : 0;
}

void RangeBus::requestFrom(uint8_t address, uint8_t count) {
  start((address << 1) | 1);
  remaining = count;
}

uint8_t RangeBus::read() {
  if (!remaining) return 0;
  uint8_t value = 0;
  if (!failed) {
    for (int i = 0; i < 8; ++i) value = (value << 1) | clockBit(true);
    clockBit(remaining == 1);
  }
  if (--remaining == 0) stop();
  return value;
}
