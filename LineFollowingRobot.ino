#include <Arduino.h>

constexpr int SENSOR_PINS[] = {PA7, PA6, PA5, PA4, PA3, PA2, PA1, PA0};
constexpr int SENSOR_COUNT = 8;
constexpr int STANDBY_PIN = PB10;
constexpr uint32_t SAMPLE_PERIOD_US = 2000;
constexpr uint32_t PRINT_PERIOD_MS = 100;

int raw[SENSOR_COUNT];
int minimum[SENSOR_COUNT];
int maximum[SENSOR_COUNT];

void resetExtrema() {
  for (int i = 0; i < SENSOR_COUNT; ++i) {
    minimum[i] = 4095;
    maximum[i] = 0;
  }
}

void printValues(const char *label, const int values[]) {
  SerialUSB.print(label);
  for (int i = 0; i < SENSOR_COUNT; ++i) {
    SerialUSB.print(',');
    SerialUSB.print(values[i]);
  }
  SerialUSB.println();
}

void setup() {
  // Keep the motor driver in standby during the sensor test.
  pinMode(STANDBY_PIN, OUTPUT);
  digitalWrite(STANDBY_PIN, LOW);

  analogReadResolution(12);
  for (int pin : SENSOR_PINS) {
    pinMode(pin, INPUT_ANALOG);
  }

  resetExtrema();
  SerialUSB.begin(115200);
}

void loop() {
  if (SerialUSB.available() && SerialUSB.read() == 'r') {
    resetExtrema();
  }

  static uint32_t lastSampleUs = 0;
  const uint32_t nowUs = micros();
  if (nowUs - lastSampleUs < SAMPLE_PERIOD_US) return;
  lastSampleUs = nowUs;

  for (int i = 0; i < SENSOR_COUNT; ++i) {
    raw[i] = analogRead(SENSOR_PINS[i]);
    minimum[i] = min(minimum[i], raw[i]);
    maximum[i] = max(maximum[i], raw[i]);
  }

  static uint32_t lastPrintMs = 0;
  const uint32_t nowMs = millis();
  if (nowMs - lastPrintMs < PRINT_PERIOD_MS) return;
  lastPrintMs = nowMs;

  SerialUSB.println("QTR,PA7,PA6,PA5,PA4,PA3,PA2,PA1,PA0");
  printValues("raw", raw);
  printValues("min", minimum);
  printValues("max", maximum);
}