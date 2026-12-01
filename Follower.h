#pragma once
#include "LineSensors.h"
#include "Drive.h"

WheelCommand updateFollower(LineReading line, uint32_t now, float forwardTravelMm);
void notifyFollowerPaused();
void resetFollower();
WheelCommand previewFollower(LineReading line, uint32_t now, bool slow = false);
struct FollowerDiagnostic {
  const char *mode;
  const char *fault;
  float filteredErrorMm;
  float rateMmS;
  float proportional;
  float integral;
  float derivative;
  float severity;
  float cornerTravelMm;
  int turnSide;
};
FollowerDiagnostic followerDiagnostic();
