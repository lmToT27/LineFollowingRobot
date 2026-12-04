#pragma once
#include <stdint.h>

enum class LineMode : uint8_t { Off, Calibrating, Ready };

struct LineReading {
  float position;  // Negative on the left, positive on the right.
  float peak;
  int first;
  int last;
  int clusterCount;
  bool outerLeft;
  bool outerRight;
};

void startLineCalibration();
bool stepLineCalibration();
LineReading readLine(uint8_t *strengths = nullptr);
int missingCalibrationSensor();  // 1..8 from left to right, or 0 when all spans pass.
void readSensorDiagnostics(LineMode mode, uint16_t *raw, uint16_t *spans);
