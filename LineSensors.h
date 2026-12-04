#pragma once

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
LineReading readLine();
bool lineCalibrationValid();
struct LineSensorDiagnostic {
  int raw, minimum, maximum;
  float strength;
};
LineSensorDiagnostic lineSensorDiagnostic(int index);
