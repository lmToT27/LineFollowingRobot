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
bool serialCalibrationActive;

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
  if (takeTraceCalibrationRequest()) {
    serialCalibrationActive = true;
    lineMode = LineMode::Off;
  }
  const bool lineSwitchOn = lineSwitch.update(ms);
  const bool lineOn = lineSwitchOn || serialCalibrationActive;
  const bool motorOn = motorSwitch.update(ms);
  motorOffSeen |= motorSwitch.offConfirmed(ms);
  const bool motorAllowed = motorOffSeen && motorOn && digitalRead(MOTOR_SWITCH_PIN) == LOW;
  if (!motorAllowed) setDriveEnabled(false);

  if (lineOn && lineMode == LineMode::Off) {
    setDriveEnabled(false);
    startLineCalibration();
    resetFollowerPreview();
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

  const bool ready = lineMode == LineMode::Ready;
  const bool run = motorAllowed && ready;
  if (run && !previousRun) {
    resetRunTrace();
    resetFollowerPreview();
  }
  previousRun = run;
  updateTofCheck(!run);

  setDriveEnabled(run);
  const bool paused = tofShouldPauseDrive();
  const bool follow = run && !paused;
  LineReading line{};
  // Calibration owns the ADC while it is in progress.
  if (ready) line = readLine();
  const uint32_t tickUs = micros();
  if (followerRunning) followerTimeUs += tickUs - lastDriveTickUs;
  lastDriveTickUs = tickUs;
  followerRunning = follow;

  WheelCommand target{0, 0}, applied{0, 0};
  FollowerDiagnostic control{};
  if (run) {
    if (paused) {
      notifyFollowerPaused();
      applied = applyDrive({0, 0});
    } else {
      target = updateFollower(line, followerTimeUs);
      control = followerDiagnostic();
      applied = applyDrive(target);
      recordRunSample(tickUs, followerTimeUs, line, target, applied, control);
    }
  } else {
    // Keep the actual controller reset while the independent preview runs.
    resetFollower();
    if (ready) {
      const FollowerPreview preview = previewFollower(line, tickUs);
      target = preview.target;
      control = preview.control;
    } else {
      resetFollowerPreview();
    }
  }
  publishLiveTrace(tickUs, elapsed, uint8_t(lineMode), !run, paused,
                   line, target, applied, control);
  pollRunTrace(!motorAllowed);
}
