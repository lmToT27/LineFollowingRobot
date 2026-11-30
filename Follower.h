#pragma once
#include "LineSensors.h"
#include "Drive.h"

WheelCommand updateFollower(LineReading line, uint32_t now);
void notifyFollowerPaused();
void resetFollower();
