#include "Config.h"
#include "DipSwitch.h"
#include "TofCheck.h"
#include "Drive.h"
#include "Follower.h"
#include "LineSensors.h"
#include "SensorSerial.h"

DipSwitch lineSwitch(LINE_SWITCH_PIN), motorSwitch(MOTOR_SWITCH_PIN);
enum class LineMode { Off, Calibrating, Ready, Failed };
LineMode lineMode = LineMode::Off;
uint32_t calibrationStartedMs;
uint32_t followerTimeUs;
bool motorOffSeen;

void setup() {
  beginDrive();
  lineSwitch.begin();
  motorSwitch.begin();
  beginTofCheck();
  pinMode(CALIBRATION_LED_PIN, OUTPUT);
  digitalWrite(CALIBRATION_LED_PIN, HIGH);
  analogReadResolution(12);
  for (int pin : SENSOR_PINS) pinMode(pin, INPUT_ANALOG);
  analogWriteResolution(8);
  beginSensorSerial();
}

void loop() {
  static uint32_t lastUpdate = micros();
  const uint32_t now = micros();
  const uint32_t elapsed = now - lastUpdate;
  if (elapsed < CONTROL_PERIOD_US) return;
  lastUpdate = now;

  const uint32_t ms = millis();
  const bool lineOn = lineSwitch.update(ms);
  const bool motorOn = motorSwitch.update(ms);
  motorOffSeen |= motorSwitch.offConfirmed(ms);
  const bool motorAllowed = motorOffSeen && motorOn && digitalRead(MOTOR_SWITCH_PIN) == LOW;
  if (!motorAllowed) setDriveEnabled(false);

  if (lineOn && lineMode == LineMode::Off) {
    setDriveEnabled(false);
    startLineCalibration();
    calibrationStartedMs = ms;
    lineMode = LineMode::Calibrating;
  } else if (!lineOn) {
    lineMode = LineMode::Off;
  }
  if (lineMode == LineMode::Calibrating && stepLineCalibration()) {
    lineMode = lineCalibrationValid() ? LineMode::Ready : LineMode::Failed;
  }

  const bool ledOn = lineMode == LineMode::Ready ||
                     (lineMode == LineMode::Calibrating &&
                      ((ms - calibrationStartedMs) / 250) % 2 == 0) ||
                     (lineMode == LineMode::Failed &&
                      ((ms - calibrationStartedMs) / 100) % 2 == 0);
  digitalWrite(CALIBRATION_LED_PIN, ledOn ? LOW : HIGH);

  const bool run = motorAllowed && lineMode == LineMode::Ready;
  updateTofCheck(!run);

  setDriveEnabled(run);
  if (run) {
    if (tofShouldPauseDrive()) {
      notifyFollowerPaused();
      applyDrive({0, 0});
    } else {
      followerTimeUs += min(elapsed, CONTROL_PERIOD_US * 2);
      applyDrive(updateFollower(readLine(), followerTimeUs));
    }
  } else {
    resetFollower();
  }
  pollSensorSerial();
}
