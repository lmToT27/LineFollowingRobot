#pragma once
#include "Config.h"

namespace kinematics {
inline float speedPerPwm() {
  if (SPEED_AT_CALIBRATION_MM_S > 0.0f)
    return SPEED_AT_CALIBRATION_MM_S / float(SPEED_CALIBRATION_PWM);
  const float unloadedMmS = 3.14159265f * WHEEL_DIAMETER_MM * MOTOR_RATED_RPM / 60.0f;
  return unloadedMmS * BATTERY_NOMINAL_VOLTAGE / MOTOR_RATED_VOLTAGE *
         ESTIMATED_LOADED_SPEED_FACTOR / 255.0f;
}
}
