#include "Config.h"
#include "TofCheck.h"
#include "src/tof/VL53L1X.h"

namespace {
VL53L1X tof;
constexpr uint32_t FRAME_PERIOD_MS = 30;
constexpr uint32_t FRAME_TIMEOUT_MS = 200;
constexpr uint32_t RETRY_MS = 1000;
constexpr uint32_t POLL_MS = 5;
bool attemptedConnection = false;
bool ranging = false;
uint32_t lastAttempt;
uint32_t lastPoll;
uint32_t lastFrame;
bool obstacle;
int clearFrames;

void updateObstacle(uint16_t distance, VL53L1X::RangeStatus status) {
  const int clearance = int(distance) - SENSOR_SETBACK_MM;
  const bool hasDistance = distance > 0 && (status == VL53L1X::RangeValid ||
                           status == VL53L1X::RangeValidNoWrapCheckFail);
  const int brakeAt = OBSTACLE_STOP_MM + OBSTACLE_BRAKE_MARGIN_MM;
  if (status == VL53L1X::RangeValidMinRangeClipped ||
      (hasDistance && clearance <= brakeAt)) {
    obstacle = true;
    clearFrames = 0;
    return;
  }

  // Only clear on confirmed open distance or SignalFail (no target in range);
  // close-range/noisy error frames must not release the brake.
  const bool clear = (hasDistance && clearance >= OBSTACLE_RESUME_MM) ||
                     status == VL53L1X::SignalFail;
  if (!clear) {
    clearFrames = 0;
  } else if (obstacle && ++clearFrames >= OBSTACLE_CLEAR_FRAMES) {
    obstacle = false;
    clearFrames = 0;
  }
}
}

void beginTofCheck() {
  pinMode(TOF_STATUS_PIN, OUTPUT);
  digitalWrite(TOF_STATUS_PIN, LOW);
}

void updateTofCheck(bool allowInit) {
  const uint32_t now = millis();
  if (!ranging) {
    if (!allowInit) return;
    if (attemptedConnection && now - lastAttempt < RETRY_MS) return;
    attemptedConnection = true;
    rangeBus.begin();
    tof.setBus(&rangeBus);
    tof.setTimeout(100);
    if (tof.init() && tof.setDistanceMode(VL53L1X::Short) &&
        tof.setMeasurementTimingBudget(20000) && !rangeBus.failed) {
      tof.startContinuous(FRAME_PERIOD_MS);
      ranging = !rangeBus.failed;
    }
    lastAttempt = lastFrame = lastPoll = millis();
    return;
  }

  if (now - lastPoll < POLL_MS) return;
  lastPoll = now;
  if (tof.dataReady() && !rangeBus.failed) {
    // A completed frame proves ranging is active even without a valid target.
    const uint16_t distance = tof.read(false);
    if (!rangeBus.failed) {
      lastFrame = now;
      updateObstacle(distance, tof.ranging_data.range_status);
      digitalWrite(TOF_STATUS_PIN, HIGH);
      return;
    }
  }
  if (rangeBus.failed || now - lastFrame >= FRAME_TIMEOUT_MS) {
    ranging = false;
    obstacle = false;
    clearFrames = 0;
    lastAttempt = now;
    digitalWrite(TOF_STATUS_PIN, LOW);
  }
}

bool tofShouldPauseDrive() {
  return obstacle;
}
