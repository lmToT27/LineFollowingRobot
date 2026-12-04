#pragma once
#include "LineSensors.h"
#include "Drive.h"
#include "FinishMark.h"

enum class FollowerMode : uint8_t { Wait, Follow, CheckAhead, CoastLost, Turn, Stopped, Finished };
void beginFollowerRun(MarkRun kind);
bool finishMarkReady();
FollowerMode followerMode();
WheelCommand updateFollower(LineReading line, uint32_t now);
void notifyFollowerPaused();
void resetFollower();
