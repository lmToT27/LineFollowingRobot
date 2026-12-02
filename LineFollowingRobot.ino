#include "Config.h"
#include "DipSwitch.h"
#include "TofCheck.h"
#include "Drive.h"
#include "Follower.h"
#include "LineSensors.h"
#include "RunTrace.h"

DipSwitch lineSwitch(LINE_SWITCH_PIN), motorSwitch(MOTOR_SWITCH_PIN);
enum class LineMode { Off, Calibrating, Ready, Failed };
LineMode lineMode = LineMode::Off;
uint32_t calibrationStartedMs;
uint32_t followerTimeUs;
uint32_t lastDriveTickUs;
bool followerRunning;
bool previousRun;
bool motorOffSeen;

void setup() {
  beginDrive();
  lineSwitch.begin();
  motorSwitch.begin();
  beginTofCheck();
  pinMode(CALIBRATION_LED_PIN, OUTPUT);
  digitalWrite(CALIBRATION_LED_PIN, HIGH);
  analogReadResolution(12);
  analogWriteResolution(8);
  beginRunTrace();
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
  if (run && !previousRun) resetRunTrace();
  previousRun = run;
  updateTofCheck(!run);

  setDriveEnabled(run);
  const bool follow = run && !tofShouldPauseDrive();
  LineReading line{};
  if (follow) line = readLine();
  const uint32_t tickUs = micros();
  // The previous command was applied for this whole interval, even on a late tick.
  if (followerRunning) followerTimeUs += tickUs - lastDriveTickUs;
  lastDriveTickUs = tickUs;
  followerRunning = follow;
  if (run) {
    if (!follow) {
      notifyFollowerPaused();
      applyDrive({0, 0});
    } else {
      const WheelCommand applied = applyDrive(updateFollower(line, followerTimeUs));
      recordRunSample(tickUs, followerTimeUs, line, applied);
    }
  } else {
    resetFollower();
    if (!motorAllowed) pollRunTrace();
  }
}
