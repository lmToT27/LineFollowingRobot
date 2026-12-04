#include "Config.h"
#include "LineSensors.h"

namespace {
int minimum[SENSOR_COUNT];
int maximum[SENSOR_COUNT];
uint32_t calibrationStart;
float inverseSpan[SENSOR_COUNT];
int missingSensor;
uint16_t lastCalibrationRaw[SENSOR_COUNT];
}

void startLineCalibration() {
  calibrationStart = millis();
  for (int i = 0; i < SENSOR_COUNT; ++i) {
    pinMode(SENSOR_PINS[i], INPUT_ANALOG);
    minimum[i] = 4095;
    maximum[i] = 0;
  }
}

bool stepLineCalibration() {
  missingSensor = 0;
  for (int i = 0; i < SENSOR_COUNT; ++i) {
    const int raw = analogRead(SENSOR_PINS[i]);
    lastCalibrationRaw[i] = raw;
    minimum[i] = min(minimum[i], raw);
    maximum[i] = max(maximum[i], raw);
    if (!missingSensor && maximum[i] - minimum[i] < MIN_SENSOR_SPAN) missingSensor = i + 1;
  }
  if (millis() - calibrationStart < CALIBRATION_MS || missingSensor) return false;
  for (int i = 0; i < SENSOR_COUNT; ++i) {
    const int span = maximum[i] - minimum[i];
    inverseSpan[i] = 1.0f / span;
  }
  return true;
}

LineReading readLine(uint8_t *strengths) {
  LineReading best = {0, 0, -1, -1, 0, false, false};
  bool bestCentral = false;
  float bestMass = 0, mass = 0, moment = 0, peak = 0;
  int first = 0;
  // One extra iteration closes a cluster that touches the right edge.
  for (int i = 0; i <= SENSOR_COUNT; ++i) {
    float strength = 0;
    if (i < SENSOR_COUNT && inverseSpan[i] > 0) {
      const float raw = (analogRead(SENSOR_PINS[i]) - minimum[i]) * inverseSpan[i];
      const float normalized = constrain(raw, 0.0f, 1.0f);
      strength = BLACK_IS_HIGH_ADC ? normalized : 1.0f - normalized;
    }
    if (strengths && i < SENSOR_COUNT) strengths[i] = uint8_t(strength * 255.0f + 0.5f);
    if (strength >= LINE_PEAK) {
      if (i <= 1) best.outerLeft = true;
      if (i >= SENSOR_COUNT - 2) best.outerRight = true;
    }
    if (strength >= CLUSTER_FLOOR) {
      if (mass == 0) first = i;
      mass += strength;
      moment += (0.2f * i - 0.7f) * strength;
      peak = max(peak, strength);
      continue;
    }
    if (mass == 0) continue;
    const int last = i - 1;
    const bool central = first <= 4 && last >= 3;
    // Prefer the central cluster so a separate edge mark cannot steer the car.
    if (peak >= LINE_PEAK) {
      ++best.clusterCount;
      if ((central && !bestCentral) || (central == bestCentral && mass > bestMass)) {
        best.position = moment / mass;
        best.peak = peak;
        best.first = first;
        best.last = last;
        bestCentral = central;
        bestMass = mass;
      }
    }
    mass = moment = peak = 0;
  }
  return best;
}

int missingCalibrationSensor() { return missingSensor; }

void readSensorDiagnostics(LineMode mode, uint16_t *raw, uint16_t *spans) {
  for (int i = 0; i < SENSOR_COUNT; ++i) {
    raw[i] = mode == LineMode::Calibrating ? lastCalibrationRaw[i] : analogRead(SENSOR_PINS[i]);
    spans[i] = mode == LineMode::Off ? 0 : maximum[i] - minimum[i];
  }
}
