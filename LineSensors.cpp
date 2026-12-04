#include "Config.h"
#include "LineSensors.h"

namespace {
int minimum[SENSOR_COUNT];
int maximum[SENSOR_COUNT];
uint32_t calibrationStart;
float inverseSpan[SENSOR_COUNT];
int lastRaw[SENSOR_COUNT];
float lastStrength[SENSOR_COUNT];
}

void startLineCalibration() {
  calibrationStart = millis();
  for (int i = 0; i < SENSOR_COUNT; ++i) {
    pinMode(SENSOR_PINS[i], INPUT_ANALOG);
    minimum[i] = 4095;
    maximum[i] = 0;
    inverseSpan[i] = 0.0f;
    lastStrength[i] = 0.0f;
  }
}

bool stepLineCalibration() {
  for (int i = 0; i < SENSOR_COUNT; ++i) {
    const int raw = analogRead(SENSOR_PINS[i]);
    lastRaw[i] = raw;
    minimum[i] = min(minimum[i], raw);
    maximum[i] = max(maximum[i], raw);
  }
  if (millis() - calibrationStart < CALIBRATION_MS) return false;
  for (int i = 0; i < SENSOR_COUNT; ++i) {
    const int span = maximum[i] - minimum[i];
    inverseSpan[i] = span >= MIN_SENSOR_SPAN ? 1.0f / span : 0.0f;
  }
  return true;
}

LineReading readLine() {
  LineReading best = {0, 0, -1, -1, 0, false, false};
  bool bestCentral = false;
  float bestMass = 0, mass = 0, moment = 0, peak = 0;
  int first = 0;
  // One extra iteration closes a cluster that touches the right edge.
  for (int i = 0; i <= SENSOR_COUNT; ++i) {
    float strength = 0;
    if (i < SENSOR_COUNT) {
      lastRaw[i] = analogRead(SENSOR_PINS[i]);
      if (inverseSpan[i] > 0) {
        const float raw = (lastRaw[i] - minimum[i]) * inverseSpan[i];
        const float normalized = constrain(raw, 0.0f, 1.0f);
        strength = BLACK_IS_HIGH_ADC ? normalized : 1.0f - normalized;
      }
      lastStrength[i] = strength;
    }
    if (strength >= LINE_PEAK) {
      if (i <= 1) best.outerLeft = true;
      if (i >= SENSOR_COUNT - 2) best.outerRight = true;
    }
    if (strength >= CLUSTER_FLOOR) {
      if (mass == 0) first = i;
      mass += strength;
      const float position = SENSOR_POSITION_STEP * (float(i) - 0.5f * (SENSOR_COUNT - 1));
      moment += position * strength;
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

bool lineCalibrationValid() {
  for (float scale : inverseSpan) {
    if (scale == 0) return false;
  }
  return true;
}

LineSensorDiagnostic lineSensorDiagnostic(int index) {
  if (index < 0 || index >= SENSOR_COUNT) return {};
  return {lastRaw[index], minimum[index], maximum[index], lastStrength[index]};
}
