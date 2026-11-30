#include "Config.h"
#include "DipSwitch.h"
#include "TofCheck.h"
#include "Drive.h"
#include "Follower.h"
#include "LineSensors.h"

DipSwitch lineSwitch(DIP_PINS[0]), motorSwitch(DIP_PINS[1]), tofSwitch(DIP_PINS[3]);
enum class LineMode { Off, Calibrating, Ready, Failed };
LineMode lineMode = LineMode::Off;
uint32_t calibrationStartedMs;
uint32_t followerTimeUs;
bool motorOffSeen;

void setup() {
  beginDrive();
  lineSwitch.begin();
  motorSwitch.begin();
  tofSwitch.begin();
  beginTofCheck();
  pinMode(CALIBRATION_LED_PIN, OUTPUT);
  digitalWrite(CALIBRATION_LED_PIN, HIGH);
  analogReadResolution(12);
  analogWriteResolution(8);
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
  const bool tofOn = tofSwitch.update(ms);

  const bool motorAllowed = motorOffSeen && motorOn && digitalRead(DIP_PINS[1]) == LOW;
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
                      ((ms - calibrationStartedMs) / 250) % 2 == 0);
  digitalWrite(CALIBRATION_LED_PIN, ledOn ? LOW : HIGH);

  updateTofCheck(tofOn);

  const bool run = motorAllowed && digitalRead(DIP_PINS[1]) == LOW &&
                   lineMode == LineMode::Ready;
  setDriveEnabled(run);
  if (run) {
    if (tofShouldPauseDrive()) {
      applyDrive({0, 0});
    } else {
      followerTimeUs += elapsed;
      applyDrive(updateFollower(readLine(), followerTimeUs));
    }
  } else {
    resetFollower();
  }
}
