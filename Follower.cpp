#include "Config.h"
#include "Follower.h"
#include <math.h>

namespace {
enum class Mode { Wait, Follow, CheckAhead, Turn };
struct FollowState {
  Mode mode;
  uint32_t modeStarted;
  uint32_t straightSince;
  uint32_t lastSteeringSample;
  int centeredSamples;
  int turnSide;
  int turnSamples;
  int rememberedTurn;
  float filteredError;
  float filteredRate;
  bool steeringActive;
  bool straight;
  bool checkedCorner;
};

FollowState state{};

WheelCommand track(float error, int base, uint32_t now) {
  if (!state.steeringActive) {
    state.filteredError = error;
    state.filteredRate = 0;
    state.steeringActive = true;
  } else {
    const float change = 0.45f * (error - state.filteredError);
    state.filteredError += change;
    const uint32_t elapsed = max(now - state.lastSteeringSample, CONTROL_PERIOD_US);
    const float rate = change * CONTROL_PERIOD_US / elapsed;
    state.filteredRate += 0.35f * (rate - state.filteredRate);
  }
  state.lastSteeringSample = now;
  const float turn = STEERING_GAIN * state.filteredError +
                     STEERING_D_GAIN * state.filteredRate;
  const float assist = constrain((fabsf(error) - ASSIST_START) /
                                 (ASSIST_FULL - ASSIST_START), 0.0f, 1.0f);
  float left = constrain(base + turn, 0.0f, float(MAX_PWM));
  float right = constrain(base - turn, 0.0f, float(MAX_PWM));
  if (error < 0) left *= 1.0f - assist;
  if (error > 0) right *= 1.0f - assist;
  return {int(left + 0.5f), int(right + 0.5f)};
}
}

WheelCommand updateFollower(LineReading line, uint32_t now) {
  const bool hasLine = line.peak >= LINE_PEAK;
  const float position = fabsf(line.position) < STEERING_DEADBAND ? 0 : line.position;
  const float error = INVERT_STEERING ? -position : position;
  const float absError = fabsf(error);
  const bool centered = hasLine && line.first >= 2 && line.first <= 4 &&
                        line.last >= 3 && line.last <= 5 && absError <= CENTER_ERROR_LIMIT;
  const bool clearCenter = centered && !line.outerLeft && !line.outerRight;
  const bool oneEdge = line.outerLeft != line.outerRight;

  if (state.mode == Mode::Wait) {
    if (!clearCenter) return {0, 0};
    state.mode = Mode::Follow;
  }

  int turnSide = 0;
  if (hasLine && absError > CENTER_ERROR_LIMIT) {
    turnSide = error > 0 ? 1 : -1;
  } else if (hasLine && oneEdge) {
    turnSide = line.outerRight ? 1 : -1;
    if (INVERT_STEERING) turnSide = -turnSide;
  }
  if (turnSide == 0 || turnSide != state.turnSide) state.turnSamples = 0;
  state.turnSide = turnSide;
  if (turnSide != 0 && state.turnSamples < CORNER_CONFIRM_SAMPLES) ++state.turnSamples;

  if (state.mode == Mode::Follow) {
    if (!hasLine) {
      resetFollower();
      return {0, 0};
    }
    if (turnSide == 0) state.checkedCorner = false;
    if (!state.checkedCorner && state.turnSamples >= CORNER_CONFIRM_SAMPLES) {
      state.mode = Mode::CheckAhead;
      state.modeStarted = now;
      state.rememberedTurn = turnSide;
      state.centeredSamples = 0;
      state.straight = false;
      state.steeringActive = false;
    }
  }

  if (state.mode == Mode::CheckAhead) {
    // Keep both wheels moving equally while checking for a straight continuation.
    if (now - state.modeStarted < TURN_PROBE_US) return {CORNER_PWM, CORNER_PWM};
    const bool lineAhead = hasLine && line.first <= 4 && line.last >= 3 &&
                           absError <= CENTER_ERROR_LIMIT;
    state.checkedCorner = lineAhead;
    state.mode = lineAhead ? Mode::Follow : Mode::Turn;
    state.modeStarted = now;
  }

  if (state.mode == Mode::Turn) {
    if (now - state.modeStarted >= CORNER_TIMEOUT_US) {
      resetFollower();
      return {0, 0};
    }
    state.centeredSamples = clearCenter ? state.centeredSamples + 1 : 0;
    if (clearCenter) {
      if (state.centeredSamples < CORNER_CENTER_SAMPLES) return {0, 0};
      state.mode = Mode::Follow;
    } else {
      const int pivot = state.rememberedTurn * CORNER_PIVOT_PWM;
      return {pivot, -pivot};
    }
  }

  const bool straight = clearCenter && absError < TURN_DIRECTION_MIN_ERROR;
  if (straight && !state.straight) state.straightSince = now;
  state.straight = straight;
  const bool fast = straight && now - state.straightSince >= STRAIGHT_CONFIRM_US;
  return track(error, fast ? STRAIGHT_PWM : CORNER_PWM, now);
}

void resetFollower() {
  state = {};
}
