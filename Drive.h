#pragma once
#include <stdint.h>

struct WheelCommand {
  int left;
  int right;
};

void beginDrive();
void setDriveEnabled(bool enabled);
WheelCommand applyDrive(WheelCommand target);
