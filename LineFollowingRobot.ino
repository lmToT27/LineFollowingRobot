#include "Config.h"
#include "DipSwitch.h"
#include "TofCheck.h"
#include "Drive.h"
#include "Follower.h"
#include "LineSensors.h"
#include "RunTrace.h"

DipSwitch lineSwitch(LINE_SWITCH_PIN), motorSwitch(MOTOR_SWITCH_PIN);
DipSwitch crossingSwitch(DIP_PINS[1]), finishSwitch(DIP_PINS[2]);
enum class LineMode { Off, Calibrating, Ready, Failed };
LineMode lineMode = LineMode::Off;
uint32_t calibrationStartedMs;
uint32_t followerTimeUs;
uint32_t lastFollowerTickUs;
bool followingLastTick;
bool runLastTick;
bool motorOffSeen;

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
  beginLineSensors();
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

  const bool showReference = !motorOn && teachCrossing && teachFinish;
  const bool ledOn = (lineMode == LineMode::Ready && (!showReference || finishMarkReady())) ||
                     (lineMode == LineMode::Calibrating &&
                      ((ms - calibrationStartedMs) / 250) % 2 == 0) ||
                     (lineMode == LineMode::Failed &&
                      ((ms - calibrationStartedMs) / 100) % 2 == 0);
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
  }
  runLastTick = run;
  serviceTraceSerial(ms, !motorAllowed);
}
