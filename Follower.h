#pragma once
#include "LineSensors.h"
#include "Drive.h"

enum class FollowMode : uint8_t { Wait, Follow, CheckAhead, CoastLost, Turn };
struct FollowerDiagnostic {
  bool pidActive;
  float error, filteredError, filteredRate;
  float kp, kd;
  float p, i, d;
  float correction, steering, base;
};

struct FollowerPreview {
  WheelCommand target;
  FollowerDiagnostic control;
};

const FollowerDiagnostic &followerDiagnostic();
FollowerPreview previewFollower(LineReading line, uint32_t now);
void resetFollowerPreview();
FollowMode followerMode();
int straightPwm();
bool setStraightPwm(int pwm);
WheelCommand updateFollower(LineReading line, uint32_t now);
void notifyFollowerPaused();
void resetFollower();
