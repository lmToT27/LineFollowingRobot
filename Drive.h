#pragma once
#include <stdint.h>

struct WheelCommand {
  int left;
  int right;
};

void beginDrive();
void setDriveEnabled(bool enabled);
void applyDrive(WheelCommand target);
WheelCommand appliedDrive();
