#include "Config.h"
#include "DipSwitch.h"
#include "TofCheck.h"
#include "Drive.h"
#include "Follower.h"
#include "LineSensors.h"
#include "Diagnostics.h"
#include <string.h>

DipSwitch lineSwitch(LINE_SWITCH_PIN), motorSwitch(MOTOR_SWITCH_PIN);
DipSwitch diagnosticSwitch(DIAGNOSTIC_SWITCH_PIN);
enum class LineMode { Off, Calibrating, Ready, Failed };
LineMode lineMode = LineMode::Off;
uint32_t calibrationStartedMs;
uint32_t followerTimeUs;
bool motorOffSeen;

void setup() {
  beginDrive();
  lineSwitch.begin();
  motorSwitch.begin();
  diagnosticSwitch.begin();
  beginTofCheck();
  pinMode(CALIBRATION_LED_PIN, OUTPUT);
  digitalWrite(CALIBRATION_LED_PIN, HIGH);
  analogReadResolution(12);
  analogWriteResolution(8);
  beginDiagnostics();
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
  const bool benchOn = diagnosticSwitch.update(ms);
  motorOffSeen |= motorSwitch.offConfirmed(ms);
  const bool motorAllowed = motorOffSeen && motorOn && digitalRead(MOTOR_SWITCH_PIN) == LOW;
  if (!motorAllowed) setDriveEnabled(false);
  pollDiagnostics(ms, motorAllowed, benchOn, lineOn);
  if (takeDiagnosticReset()) resetFollower();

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

  bool ledOn = lineMode == LineMode::Ready ||
                     (lineMode == LineMode::Calibrating &&
                      ((ms - calibrationStartedMs) / 250) % 2 == 0) ||
                     (lineMode == LineMode::Failed &&
                      ((ms - calibrationStartedMs) / 100) % 2 == 0);
  const DiagnosticMode operation = diagnosticMode();
  const bool ready = lineMode == LineMode::Ready;
  const bool run = motorAllowed && (operation == DiagnosticMode::Pulse ||
      (ready && (operation == DiagnosticMode::Follow || operation == DiagnosticMode::Bench)));
  updateTofCheck(!run);
  const bool paused = tofShouldPauseDrive();
  const LineReading line = lineMode == LineMode::Calibrating ?
      LineReading{0, 0, -1, -1, 0, false, false} : readLine();
  WheelCommand target{0, 0};

  setDriveEnabled(run);
  if (operation == DiagnosticMode::Observe || operation == DiagnosticMode::Bench) {
    if (ready) {
      target = previewFollower(line, now, operation == DiagnosticMode::Bench);
      if (operation == DiagnosticMode::Bench) {
        if (line.outerLeft && line.outerRight) target = {0, 0};
        const int magnitude = max(abs(target.left), abs(target.right));
        if (magnitude > OFFLINE_PREVIEW_MAX_PWM) {
          target.left = target.left * OFFLINE_PREVIEW_MAX_PWM / magnitude;
          target.right = target.right * OFFLINE_PREVIEW_MAX_PWM / magnitude;
        }
      }
    } else resetFollower();
    if (run && !paused) applyDrive(target, elapsed);
    else if (run) applyDrive({0, 0}, elapsed);
  } else if (run) {
    if (paused) {
      notifyFollowerPaused();
      cancelDiagnosticPulse();
      applyDrive({0, 0}, elapsed);
    } else if (operation == DiagnosticMode::Pulse) {
      target = diagnosticPulseTarget();
      applyDrive(target, elapsed);
    } else {
      followerTimeUs += elapsed;
      const float travelMm = estimateDriveTravelMm(elapsed);
      target = updateFollower(line, followerTimeUs, travelMm);
      applyDrive(target, elapsed);
    }
  } else {
    // Cut power immediately on raw SW4 OFF, but only clear a latched failure
    // after the OFF position is debounced (not a brief contact bounce).
    if (motorSwitch.offConfirmed(ms) || !ready) resetFollower();
    else notifyFollowerPaused();
  }

  if (operation == DiagnosticMode::Bench && ready) {
    const uint32_t phase = ms % 1000;
    if (line.peak < LINE_PEAK) ledOn = false;
    else if (line.outerLeft && line.outerRight) ledOn = phase < 800 && phase % 200 < 100;
    else if (line.position < -STEERING_DEADBAND) ledOn = phase < 120;
    else if (line.position > STEERING_DEADBAND) ledOn = phase < 120 || (phase >= 240 && phase < 360);
    else ledOn = true;
  } else if (strcmp(followerDiagnostic().mode, "RECOVER") == 0) {
    ledOn = (ms / 250) % 2 == 0;
  } else if (operation == DiagnosticMode::Pulse ||
             strcmp(followerDiagnostic().mode, "FAULT") == 0) {
    ledOn = (ms / 100) % 2 == 0;
  }
  digitalWrite(CALIBRATION_LED_PIN, ledOn ? LOW : HIGH);
  publishDiagnostics(ms, elapsed, int(lineMode), motorAllowed, paused, line, target);
}
