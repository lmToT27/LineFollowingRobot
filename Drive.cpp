#include "Config.h"
#include "Drive.h"
#include "Kinematics.h"

namespace {
struct Motor {
  int pwm, in1, in2;
  bool inverted;
  int applied;
};
Motor left = {LEFT_MOTOR_PWM_PIN, LEFT_MOTOR_IN1_PIN, LEFT_MOTOR_IN2_PIN,
              INVERT_LEFT_MOTOR, 0};
Motor right = {RIGHT_MOTOR_PWM_PIN, RIGHT_MOTOR_IN1_PIN, RIGHT_MOTOR_IN2_PIN,
               INVERT_RIGHT_MOTOR, 0};
bool driveEnabled;

void writeMotor(Motor &motor, int cmd) {
  const int signedCmd = motor.inverted ? -cmd : cmd;
  digitalWrite(motor.in1, signedCmd >= 0 ? HIGH : LOW);
  digitalWrite(motor.in2, signedCmd <= 0 ? HIGH : LOW);
  analogWrite(motor.pwm, abs(cmd));
  motor.applied = cmd;
}

void applyMotor(Motor &motor, int target, uint32_t elapsedUs) {
  target = constrain(target, -MAX_PWM, MAX_PWM);
  // Ramp through zero before changing direction.
  if (target * motor.applied < 0) target = 0;
  const int step = abs(target) < abs(motor.applied) ? PWM_BRAKE_STEP : PWM_ACCEL_STEP;
  const uint32_t dt = constrain(elapsedUs, 1U, CONTROL_PERIOD_US * 4U);
  const int limit = max(1, int(uint32_t(step) * dt / CONTROL_PERIOD_US));
  const int delta = constrain(target - motor.applied, -limit, limit);
  if (delta) writeMotor(motor, motor.applied + delta);
}
}

void beginDrive() {
  analogWriteFrequency(MOTOR_PWM_FREQ_HZ);
  pinMode(STANDBY_PIN, OUTPUT);
  digitalWrite(STANDBY_PIN, LOW);
  Motor *motors[] = {&left, &right};
  for (Motor *motor : motors) {
    pinMode(motor->pwm, OUTPUT);
    pinMode(motor->in1, OUTPUT);
    pinMode(motor->in2, OUTPUT);
    writeMotor(*motor, 0);
  }
}

void setDriveEnabled(bool enabled) {
  if (!enabled) digitalWrite(STANDBY_PIN, LOW);
  if (driveEnabled == enabled) return;
  writeMotor(left, 0);
  writeMotor(right, 0);
  if (enabled) digitalWrite(STANDBY_PIN, HIGH);
  driveEnabled = enabled;
}

void applyDrive(WheelCommand target, uint32_t elapsedUs) {
  if (!driveEnabled) return;
  if (target.left == 0 && target.right == 0) {
    if (left.applied) writeMotor(left, 0);
    if (right.applied) writeMotor(right, 0);
    return;
  }
  applyMotor(left, target.left, elapsedUs);
  applyMotor(right, target.right, elapsedUs);
}

float estimateDriveTravelMm(uint32_t elapsedUs) {
  if (!driveEnabled) return 0.0f;
  // The previous PWM remained applied for the entire interval, including jitter.
  const float dt = float(elapsedUs) * 1e-6f;
  return 0.5f * float(left.applied + right.applied) * kinematics::speedPerPwm() * dt;
}

WheelCommand appliedDrive() {
  return {left.applied, right.applied};
}
