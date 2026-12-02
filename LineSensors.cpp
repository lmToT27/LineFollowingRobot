#include "Config.h"
#include "LineSensors.h"

namespace {
int minimum[SENSOR_COUNT];
int maximum[SENSOR_COUNT];
uint32_t calibrationStart;
float inverseSpan[SENSOR_COUNT];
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
  for (int i = 0; i < SENSOR_COUNT; ++i) {
    const int raw = analogRead(SENSOR_PINS[i]);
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
  LineReading best{};
  best.first = best.last = -1;
  bool bestCentral = false;
  float bestMass = 0, mass = 0, moment = 0, peak = 0;
  float leftShoulder = 0;
  int first = 0;
  // One extra iteration closes a cluster that touches the right edge.
  for (int i = 0; i <= SENSOR_COUNT; ++i) {
    float strength = 0;
    if (i < SENSOR_COUNT && inverseSpan[i] > 0) {
      const float raw = (analogRead(SENSOR_PINS[i]) - minimum[i]) * inverseSpan[i];
      const float normalized = constrain(raw, 0.0f, 1.0f);
      strength = BLACK_IS_HIGH_ADC ? normalized : 1.0f - normalized;
    }
    if (strength >= LINE_PEAK) {
      best.activeMask |= uint8_t(1U << i);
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
    if (mass == 0) {
      leftShoulder = strength;
      continue;
    }
    const int last = i - 1;
    const bool central = first <= 4 && last >= 3;
    // Prefer the central cluster so a separate edge mark cannot steer the car.
    if (peak >= LINE_PEAK) {
      // The thresholds decide connectivity. Include the two immediate analog
      // neighbours in the centroid so a threshold crossing does not drop an
      // entire sensor's weight from the steering signal.
      const float edgeMoment = (0.2f * (first - 1) - 0.7f) * leftShoulder +
                               (0.2f * i - 0.7f) * strength;
      const float position = (moment + edgeMoment) / (mass + leftShoulder + strength);
      if (best.clusterCount == 0 || PREFERRED_BRANCH_SIDE > 0)
        best.preferredBranchPosition = position;
      ++best.clusterCount;
      if ((central && !bestCentral) || (central == bestCentral && mass > bestMass)) {
        best.position = position;
        best.peak = peak;
        best.first = first;
        best.last = last;
        bestCentral = central;
        bestMass = mass;
      }
    }
    mass = moment = peak = 0;
    leftShoulder = strength;
  }
  return best;
}

bool lineCalibrationValid() {
  for (float scale : inverseSpan) {
    if (scale == 0) return false;
  }
  return true;
}
