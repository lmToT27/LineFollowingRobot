#pragma once
#include <stdint.h>

struct LineReading {
  float position;  // Negative on the left, positive on the right.
  float peak;
  int first;
  int last;
  int clusterCount;
  bool outerLeft;
  bool outerRight;
  uint8_t activeMask;  // Bit 0 is the leftmost sensor, set at LINE_PEAK.
  float preferredBranchPosition;  // Outermost valid cluster on the preferred side.
};

void startLineCalibration();
bool stepLineCalibration();
LineReading readLine();
bool lineCalibrationValid();
