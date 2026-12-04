#include "Config.h"
#include "DipSwitch.h"
#include "TofCheck.h"
#include "Drive.h"
#include "Follower.h"
#include "LineSensors.h"
#include "RunTrace.h"

DipSwitch lineSwitch(LINE_SWITCH_PIN), motorSwitch(MOTOR_SWITCH_PIN);
DipSwitch crossingSwitch(DIP_PINS[1]), finishSwitch(DIP_PINS[2]);
LineMode lineMode = LineMode::Off;
uint32_t calibrationStartedMs;
uint32_t followerTimeUs;
uint32_t lastFollowerTickUs;
bool followingLastTick;
bool runLastTick;
bool motorOffSeen;

bool calibrationLedOn(uint32_t elapsedMs) {
  if (elapsedMs < CALIBRATION_MS) return (elapsedMs / 250) % 2 == 0;
  // A group of 1..8 flashes identifies the first channel still missing contrast.
  const uint32_t pulseMs = 200;
  const uint32_t groupMs = 2 * pulseMs * missingCalibrationSensor();
  const uint32_t phase = (elapsedMs - CALIBRATION_MS) % (groupMs + 1000);
  return phase < groupMs && (phase / pulseMs) % 2 == 0;
}

void setup() {
  beginDrive();
  lineSwitch.begin();
  motorSwitch.begin();
  crossingSwitch.begin();
  finishSwitch.begin();
  beginTofCheck();
  pinMode(CALIBRATION_LED_PIN, OUTPUT);
  digitalWrite(CALIBRATION_LED_PIN, HIGH);
  analogReadResolution(12);
  analogWriteResolution(8);
  beginTrace();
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
  const bool teachCrossing = crossingSwitch.update(ms);
  const bool teachFinish = finishSwitch.update(ms);
  const bool motorSwitchLow = digitalRead(MOTOR_SWITCH_PIN) == LOW;

  if (lineOn && lineMode == LineMode::Off) {
    setDriveEnabled(false);
    startLineCalibration();
    calibrationStartedMs = ms;
    lineMode = LineMode::Calibrating;
  } else if (!lineOn) {
    lineMode = LineMode::Off;
  }
  motorOffSeen |= motorSwitch.offConfirmed(ms);
  if (lineMode == LineMode::Calibrating) {
    if (motorSwitchLow) motorOffSeen = false;
    if (stepLineCalibration()) lineMode = LineMode::Ready;
  }
  const bool motorAllowed = motorOffSeen && motorOn && motorSwitchLow;

  const bool showReference = !motorOn && teachCrossing && teachFinish;
  const bool ledOn = (lineMode == LineMode::Ready && (!showReference || finishMarkReady())) ||
                     (lineMode == LineMode::Calibrating && calibrationLedOn(ms - calibrationStartedMs));
  digitalWrite(CALIBRATION_LED_PIN, ledOn ? LOW : HIGH);

  const bool run = motorAllowed && lineMode == LineMode::Ready && !(teachCrossing && teachFinish);
  if (!run) setDriveEnabled(false);
  updateTofCheck(!run);

  if (run) {
    setDriveEnabled(true);
    if (!runLastTick) {
      beginFollowerRun(teachCrossing ? MarkRun::TeachCrossing :
                       teachFinish ? MarkRun::TeachFinish : MarkRun::Race);
      startTrace();
    }
    const bool paused = tofShouldPauseDrive() || followerMode() == FollowerMode::Stopped ||
                        followerMode() == FollowerMode::Finished;
    LineReading line{};
    if (!paused) line = readLine(traceStrengths());
    const uint32_t sampleUs = micros();
    if (followingLastTick) followerTimeUs += sampleUs - lastFollowerTickUs;
    followingLastTick = !paused;
    lastFollowerTickUs = sampleUs;
    if (paused) {
      notifyFollowerPaused();
      applyDrive({0, 0});
    } else {
      applyDrive(updateFollower(line, followerTimeUs));
#if defined(USBCON) && defined(USBD_USE_CDC)
      recordTrace(sampleUs, followerMode(), appliedDrive());
#endif
    }
  } else {
    resetFollower();
    followingLastTick = false;
    followerTimeUs = 0;
    if (!motorSwitchLow) serviceTrace(ms, lineMode, ledOn);
  }
  runLastTick = run;
}
