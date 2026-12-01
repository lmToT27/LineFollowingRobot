#pragma once
#include <stdint.h>

struct WheelCommand {
  int left;
  int right;
};

void beginDrive();
void setDriveEnabled(bool enabled);
void applyDrive(WheelCommand target, uint32_t elapsedUs);
// Estimated signed axle travel over the preceding interval, using applied PWM.
float estimateDriveTravelMm(uint32_t elapsedUs);
WheelCommand appliedDrive();
