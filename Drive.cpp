#include "Config.h"
#include "Drive.h"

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

int motorDelta(const Motor &motor, int target) {
  target = constrain(target, -MAX_PWM, MAX_PWM);
  // Ramp through zero before changing direction.
  if (target * motor.applied < 0) target = 0;
  return target - motor.applied;
}

void applyMotor(Motor &motor, int delta, int largestDelta) {
  // Advance both wheels by the same fraction of their requested change.
  if (largestDelta > PWM_STEP) {
    const int rounded = (abs(delta) * PWM_STEP + largestDelta / 2) / largestDelta;
    delta = delta < 0 ? -rounded : rounded;
  }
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

WheelCommand applyDrive(WheelCommand target) {
  if (!driveEnabled) return {0, 0};
  if (target.left == 0 && target.right == 0) {
    if (left.applied) writeMotor(left, 0);
    if (right.applied) writeMotor(right, 0);
    return {0, 0};
  }
  const int leftDelta = motorDelta(left, target.left);
  const int rightDelta = motorDelta(right, target.right);
  const int largestDelta = max(abs(leftDelta), abs(rightDelta));
  applyMotor(left, leftDelta, largestDelta);
  applyMotor(right, rightDelta, largestDelta);
  return {left.applied, right.applied};
}
