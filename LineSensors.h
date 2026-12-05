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
};

void beginLineSensors();
void readRawLineSensors(uint16_t raw[]);
void startLineCalibration();
bool stepLineCalibration();
LineReading readLine(uint8_t *strengths = nullptr);
bool lineCalibrationValid();
