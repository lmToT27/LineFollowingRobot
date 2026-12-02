#pragma once
#include "LineSensors.h"
#include "Drive.h"

enum class FollowMode : uint8_t { Wait, Follow, CheckAhead, CoastLost, Turn };
FollowMode followerMode();
int straightPwm();
bool setStraightPwm(int pwm);
WheelCommand updateFollower(LineReading line, uint32_t now);
void notifyFollowerPaused();
void resetFollower();
