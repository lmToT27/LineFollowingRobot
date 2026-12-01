#include <assert.h>
#include <stdio.h>
#include "../Follower.cpp"
#include "../Drive.cpp"
#include "../LineSensors.cpp"
#include "../Diagnostics.cpp"
#include "../LineFollowingRobot.ino"

int testPwm[32] = {}, testAdc[32] = {};
uint32_t testMillis, testMicros;
TestSerial Serial;
bool testObstacle;
void beginTofCheck() {}
void updateTofCheck(bool) {}
bool tofShouldPauseDrive() { return testObstacle; }

void ticks(int count) {
  while (count--) {
    testMicros += CONTROL_PERIOD_US;
    testMillis = testMicros / 1000;
    loop();
  }
}
void allSensors(int raw) {
  for (int pin : SENSOR_PINS) testAdc[pin] = raw;
}

int main() {
  Serial.connected = false;
  for (int pin : DIP_PINS) testDigitalPins()[pin] = HIGH;
  allSensors(100);
  setup();
  ticks(20);
  testDigitalPins()[DIAGNOSTIC_SWITCH_PIN] = LOW;
  testDigitalPins()[LINE_SWITCH_PIN] = LOW;
  ticks(30);
  allSensors(3000);
  ticks(30);
  allSensors(100);
  ticks(1600);
  assert(lineMode == LineMode::Ready);
  assert(diagnosticMode() == DiagnosticMode::Bench);
  assert(appliedDrive().left == 0 && appliedDrive().right == 0);
  assert(testDigitalPins()[CALIBRATION_LED_PIN] == HIGH); // no line: LED off

  testAdc[SENSOR_PINS[3]] = testAdc[SENSOR_PINS[4]] = 3000;
  ticks(20);
  assert(testDigitalPins()[CALIBRATION_LED_PIN] == LOW); // centered: LED on
  testDigitalPins()[MOTOR_SWITCH_PIN] = LOW;
  ticks(50);
  assert(appliedDrive().left > 0 && appliedDrive().left == appliedDrive().right);
  allSensors(100);
  testAdc[SENSOR_PINS[0]] = testAdc[SENSOR_PINS[1]] = 3000;
  ticks(100);
  assert(appliedDrive().left < appliedDrive().right);
  assert(abs(appliedDrive().left) <= OFFLINE_PREVIEW_MAX_PWM);
  assert(abs(appliedDrive().right) <= OFFLINE_PREVIEW_MAX_PWM);
  testDigitalPins()[MOTOR_SWITCH_PIN] = HIGH;
  ticks(1);
  assert(appliedDrive().left == 0 && appliedDrive().right == 0);

  testDigitalPins()[DIAGNOSTIC_SWITCH_PIN] = HIGH;
  ticks(30);
  testDigitalPins()[MOTOR_SWITCH_PIN] = LOW;
  ticks(30);
  allSensors(100);
  ticks(int(LINE_RECOVERY_TIMEOUT_US / CONTROL_PERIOD_US) + 10);
  assert(state.mode == Mode::Fault);
  testDigitalPins()[MOTOR_SWITCH_PIN] = HIGH;
  ticks(1); // raw OFF cuts power, but a 2 ms contact bounce must not rearm
  assert(state.mode == Mode::Fault);
  testDigitalPins()[MOTOR_SWITCH_PIN] = LOW;
  ticks(1);
  assert(state.mode == Mode::Fault && appliedDrive().left == 0);
  testDigitalPins()[MOTOR_SWITCH_PIN] = HIGH;
  ticks(30);
  assert(state.mode == Mode::Wait);
  testDigitalPins()[DIAGNOSTIC_SWITCH_PIN] = LOW;
  ticks(30);

  // The actual sketch runs the offline speed test without line calibration or
  // USB; it stops at its deadline and does not retrigger while SW4 stays ON.
  testDigitalPins()[LINE_SWITCH_PIN] = HIGH;
  ticks(50);
  assert(diagnosticMode() == DiagnosticMode::Observe);
  testDigitalPins()[MOTOR_SWITCH_PIN] = LOW;
  ticks(50);
  assert(diagnosticMode() == DiagnosticMode::Pulse);
  assert(appliedDrive().left == OFFLINE_TEST_PWM && appliedDrive().right == OFFLINE_TEST_PWM);
  ticks(int(OFFLINE_TEST_MS * 1000 / CONTROL_PERIOD_US));
  assert(diagnosticMode() == DiagnosticMode::Observe);
  assert(appliedDrive().left == 0 && appliedDrive().right == 0);
  ticks(100);
  assert(appliedDrive().left == 0);

  testDigitalPins()[MOTOR_SWITCH_PIN] = HIGH;
  ticks(50);
  testDigitalPins()[MOTOR_SWITCH_PIN] = LOW;
  ticks(50);
  assert(diagnosticMode() == DiagnosticMode::Pulse);
  testObstacle = true;
  ticks(1);
  assert(diagnosticMode() == DiagnosticMode::Observe);
  assert(appliedDrive().left == 0 && appliedDrive().right == 0);

  // Actual-loop regression for the reported behavior: a short ADC dropout
  // recovers without SW4, and a prolonged loss stops but accepts a deliberate
  // stable re-placement on the centered stripe.
  testObstacle = false;
  testDigitalPins()[MOTOR_SWITCH_PIN] = HIGH;
  testDigitalPins()[DIAGNOSTIC_SWITCH_PIN] = HIGH;
  allSensors(100);
  testDigitalPins()[LINE_SWITCH_PIN] = LOW;
  ticks(30);
  allSensors(3000);
  ticks(30);
  allSensors(100);
  ticks(1600);
  assert(lineMode == LineMode::Ready);
  testAdc[SENSOR_PINS[3]] = testAdc[SENSOR_PINS[4]] = 3000;
  testDigitalPins()[MOTOR_SWITCH_PIN] = LOW;
  ticks(50);
  assert(state.mode == Mode::Follow);
  allSensors(100);
  ticks(50); // 100 ms, used to become a latched NO_DIRECTION fault
  assert(state.mode == Mode::Recover && state.fault == Fault::None);
  testAdc[SENSOR_PINS[3]] = testAdc[SENSOR_PINS[4]] = 3000;
  ticks(int(LINE_REACQUIRE_CONFIRM_US / CONTROL_PERIOD_US) + 10);
  assert(state.mode == Mode::Follow);
  assert(appliedDrive().left > 0 && appliedDrive().right > 0);
  allSensors(100);
  ticks(int(LINE_RECOVERY_TIMEOUT_US / CONTROL_PERIOD_US) + 10);
  assert(state.mode == Mode::Fault && state.fault == Fault::RecoveryTimeout);
  assert(appliedDrive().left == 0 && appliedDrive().right == 0);
  testAdc[SENSOR_PINS[3]] = testAdc[SENSOR_PINS[4]] = 3000;
  ticks(int(STOPPED_LINE_RESUME_US / CONTROL_PERIOD_US) + 10);
  assert(state.mode == Mode::Follow && state.fault == Fault::None);
  assert(appliedDrive().left > 0 && appliedDrive().right > 0);
  puts("Sketch offline diagnostics integration tests passed.");
}
