#include "Config.h"
#include "Follower.h"
#include <math.h>

namespace {
using Mode = FollowMode;

struct FollowState {
  Mode mode;
  uint32_t modeStarted;
  uint32_t lastSteeringSample;
  uint32_t lastBothEdgesAt;
  int centeredSamples;
  int aheadSamples;
  int turnSide;
  int turnSamples;
  int splitSamples;
  int rememberedTurn;
  int lastLineSide;
  float lastAbsError;
  float filteredError;
  float filteredRate;
  float integral;
  float curveSeverity;
  bool steeringActive;
  bool departedCenter;
  int suppressedTurnDir;
  bool hasSeenBothEdges;
};

FollowState state{};
FollowState previewState{};
FollowerDiagnostic diagnostic{};
int cruisePwm = STRAIGHT_PWM;

WheelCommand track(float error, bool capCornerSpeed, uint32_t now) {
  const float absError = fabsf(error);
  const float previousAbsError = state.steeringActive ? fabsf(state.filteredError) : 0.0f;
  const float instantSeverity = constrain(
      (max(absError, previousAbsError) - CURVE_START_ERROR) /
          (CURVE_FULL_ERROR - CURVE_START_ERROR),
      0.0f, 1.0f);

  if (!state.steeringActive) {
    state.filteredError = error;
    state.filteredRate = 0.0f;
    state.integral = 0.0f;
    state.curveSeverity = instantSeverity;
    state.steeringActive = true;
    state.lastSteeringSample = now;
  } else {
    const float change = 0.50f * (error - state.filteredError);
    state.filteredError += change;
    const uint32_t elapsed = max(now - state.lastSteeringSample, CONTROL_PERIOD_US);
    const float rate = change * float(CONTROL_PERIOD_US) / float(elapsed);
    state.filteredRate += 0.35f * (rate - state.filteredRate);
    state.lastSteeringSample = now;

    // Asymmetric speed envelope: slow down quickly into curves, recover smoothly on straights.
    const float speedAlpha = instantSeverity > state.curveSeverity ? 0.55f : 0.04f;
    state.curveSeverity += speedAlpha * (instantSeverity - state.curveSeverity);

    // Leaky anti-windup integral: decays rapidly at center or on sign reversal.
    if (error == 0.0f || (error * state.integral < 0.0f)) {
      state.integral *= 0.80f;
    } else {
      const float dtSec = float(min(elapsed, CONTROL_PERIOD_US * 4U)) * 1e-6f;
      state.integral += error * dtSec;
      const float maxInt = INTEGRAL_MAX_PWM / KI_GAIN;
      state.integral = constrain(state.integral, -maxInt, maxInt);
    }
  }

  const float kp = KP_MIN + (KP_MAX - KP_MIN) * instantSeverity;
  const float kd = KD_MIN + (KD_MAX - KD_MIN) * instantSeverity;
  const float turn = kp * state.filteredError +
                     KI_GAIN * state.integral +
                     kd * state.filteredRate;

  const float adaptiveBase = float(cruisePwm) -
                             float(cruisePwm - CORNER_PWM) * state.curveSeverity;
  const float base = capCornerSpeed ? min(adaptiveBase, float(CORNER_PWM)) : adaptiveBase;

  const float reverseFrac = constrain(
      (absError - REVERSE_ASSIST_START) / (REVERSE_ASSIST_FULL - REVERSE_ASSIST_START),
      0.0f, 1.0f);
  const float minWheel = -reverseFrac * float(MAX_REVERSE_STEER_PWM);

  // Give up forward PWM first when the outside wheel reaches its limit.
  // Keep the same steering differential until the inside wheel also saturates.
  const float halfRange = (float(MAX_PWM) - minWheel) * 0.5f;
  const float steering = constrain(turn, -halfRange, halfRange);
  const float magnitude = fabsf(steering);
  const float limitedBase = constrain(base, minWheel + magnitude, float(MAX_PWM) - magnitude);
  const float left = limitedBase + steering;
  const float right = limitedBase - steering;
  diagnostic = {true, error, state.filteredError, state.filteredRate, kp, kd,
                kp * state.filteredError, KI_GAIN * state.integral, kd * state.filteredRate,
                turn, steering, limitedBase};
  return {int(lroundf(left)), int(lroundf(right))};
}

void enterTurn(int dir, uint32_t now, bool departedCenter) {
  state.rememberedTurn = dir;
  state.mode = Mode::Turn;
  state.modeStarted = now;
  state.centeredSamples = 0;
  state.departedCenter = departedCenter;
  state.steeringActive = false;
}
}

WheelCommand updateFollower(LineReading line, uint32_t now) {
  const bool hasLine = line.peak >= LINE_PEAK;
  const float position = fabsf(line.position) < STEERING_DEADBAND ? 0.0f : line.position;
  const float error = INVERT_STEERING ? -position : position;
  diagnostic = {};
  diagnostic.error = error;
  const float absError = fabsf(error);
  const int width = hasLine ? (line.last - line.first + 1) : 0;
  const bool centered = hasLine && line.first >= 2 && line.first <= 4 &&
                        line.last >= 3 && line.last <= 5 &&
                        absError <= CENTER_ERROR_LIMIT;
  const bool clearCenter = centered && !line.outerLeft && !line.outerRight;
  const bool middlePairActive = (line.activeMask & 0x18) != 0;
  const bool oneEdge = hasLine && (line.outerLeft != line.outerRight);
  const bool bothEdges = hasLine && line.outerLeft && line.outerRight;
  const bool wideBar = bothEdges && line.clusterCount == 1;
  const bool mergedMark = middlePairActive && line.clusterCount == 1 &&
                          (wideBar || (oneEdge && width >= CORNER_WIDTH_MIN));
  const int preferredDir = INVERT_STEERING ? -PREFERRED_BRANCH_SIDE : PREFERRED_BRANCH_SIDE;

  if (wideBar) {
    state.hasSeenBothEdges = true;
    state.lastBothEdgesAt = now;
    state.lastLineSide = 0;
  } else if (hasLine) {
    state.lastAbsError = absError;
    if (oneEdge) {
      state.lastLineSide = line.outerRight ? 1 : -1;
      if (INVERT_STEERING) state.lastLineSide = -state.lastLineSide;
    } else if (error == 0.0f) {
      state.lastLineSide = 0;
    } else if (absError >= 0.05f) {
      state.lastLineSide = error > 0.0f ? 1 : -1;
    }
  }

  if (state.mode == Mode::Wait) {
    if (!clearCenter) return {0, 0};
    state.mode = Mode::Follow;
    state.modeStarted = now;
  }

  // Follow a visibly separate arm directly. Confirm it before abandoning the
  // current cluster, so one stray edge sample cannot select a branch.
  if ((state.mode == Mode::Follow || state.mode == Mode::CheckAhead) && line.clusterCount >= 2) {
    if (state.splitSamples < CORNER_CONFIRM_SAMPLES) {
      ++state.splitSamples;
      if (state.splitSamples == CORNER_CONFIRM_SAMPLES) state.steeringActive = false;
    }
    if (state.splitSamples >= CORNER_CONFIRM_SAMPLES) {
      const float branchError = INVERT_STEERING ? -line.preferredBranchPosition
                                               : line.preferredBranchPosition;
      state.mode = Mode::Follow;
      state.hasSeenBothEdges = false;
      state.suppressedTurnDir = preferredDir;
      state.turnSamples = 0;
      state.lastLineSide = (branchError > 0) - (branchError < 0);
      state.lastAbsError = fabsf(branchError);
      return track(branchError, true, now);
    }
  } else {
    state.splitSamples = 0;
  }

  const bool cornerSignature = wideBar ||
      (oneEdge && (width >= CORNER_WIDTH_MIN || (line.clusterCount >= 2 && centered)));
  int turnSide = 0;
  if (cornerSignature) {
    turnSide = wideBar ? PREFERRED_BRANCH_SIDE : (line.outerRight ? 1 : -1);
    if (INVERT_STEERING) turnSide = -turnSide;
    if (turnSide == state.suppressedTurnDir) turnSide = 0;
  } else {
    state.suppressedTurnDir = 0;
  }
  if (turnSide == 0 || turnSide != state.turnSide) state.turnSamples = 0;
  state.turnSide = turnSide;
  if (turnSide != 0 && state.turnSamples < CORNER_CONFIRM_SAMPLES) ++state.turnSamples;

  if (state.mode == Mode::Follow) {
    if (!hasLine) {
      state.mode = Mode::CoastLost;
      state.modeStarted = now;
      state.steeringActive = false;
    } else if (state.turnSamples >= CORNER_CONFIRM_SAMPLES) {
      state.mode = Mode::CheckAhead;
      state.modeStarted = now;
      state.rememberedTurn = turnSide;
      state.centeredSamples = 0;
      state.aheadSamples = 0;
      state.turnSamples = 0;
      state.steeringActive = false;
    }
  }

  if (state.mode == Mode::CoastLost) {
    if (hasLine) {
      state.mode = Mode::Follow;
    } else {
      const bool recentBothEdges =
          state.hasSeenBothEdges && (now - state.lastBothEdgesAt <= BOTH_EDGES_MEMORY_US);
      const bool sharpEdgeLoss =
          !recentBothEdges && state.lastAbsError >= EDGE_LOSS_ERROR_MIN &&
          state.lastLineSide != 0;
      const uint32_t coastLimit = sharpEdgeLoss ? (CONTROL_PERIOD_US * 3) : LINE_LOSS_COAST_US;

      if (now - state.modeStarted < coastLimit) {
        const int bias = sharpEdgeLoss ? (state.lastLineSide * 15) : 0;
        return {CORNER_PWM + bias, CORNER_PWM - bias};
      }

      // At the end of a straight spur the last centered sample has no side.
      // Search for the return line; Turn already bounds the search duration.
      const int dir = !recentBothEdges && state.lastLineSide ? state.lastLineSide : preferredDir;
      enterTurn(dir, now, true);
    }
  }

  if (state.mode == Mode::CheckAhead) {
    const bool lineAhead = mergedMark || (hasLine && line.first <= 4 && line.last >= 3 &&
                                          absError <= CENTER_ERROR_LIMIT);
    if (clearCenter) state.aheadSamples = max(state.aheadSamples, 0) + 1;
    else if (!lineAhead) state.aheadSamples = min(state.aheadSamples, 0) - 1;
    else state.aheadSamples = 0;

    const bool confirmedAhead = state.aheadSamples >= CORNER_CONFIRM_SAMPLES;
    const bool confirmedLoss = state.aheadSamples <= -CORNER_CONFIRM_SAMPLES;
    if (confirmedAhead || confirmedLoss || now - state.modeStarted >= TURN_ADVANCE_LIMIT_US) {
      if (lineAhead && state.rememberedTurn != preferredDir) {
        state.mode = Mode::Follow;
        state.suppressedTurnDir = state.rememberedTurn;
      } else {
        enterTurn(state.rememberedTurn, now, !middlePairActive);
      }
    } else {
      if (lineAhead) return track(mergedMark ? 0.0f : error, true, now);
      state.steeringActive = false;
      return {0, 0};
    }
  }

  if (state.mode == Mode::Turn) {
    if (now - state.modeStarted >= CORNER_TIMEOUT_US) {
      resetFollower();
      return {0, 0};
    }
    // A straight continuation may still be under the middle pair when a
    // branch is selected. It cannot count as reacquiring the new arm.
    if (!middlePairActive) state.departedCenter = true;
    const bool caught = state.departedCenter && middlePairActive && clearCenter;
    state.centeredSamples = caught ? state.centeredSamples + 1 : 0;
    if (caught) {
      if (state.centeredSamples < CORNER_CENTER_SAMPLES) return {0, 0};
      state.mode = Mode::Follow;
      state.steeringActive = false;
      state.suppressedTurnDir = state.rememberedTurn;
    } else {
      const int mag = (hasLine && absError <= 0.45f)
                          ? CORNER_PIVOT_CATCH_PWM
                          : CORNER_PIVOT_PWM;
      const int pivot = state.rememberedTurn * mag;
      return {pivot, -pivot};
    }
  }

  // In Follow mode: hold straight and slow down across wide T/crossroad bars.
  const bool ambiguousCenter = mergedMark || bothEdges;
  return track(ambiguousCenter ? 0.0f : error, ambiguousCenter, now);
}

void notifyFollowerPaused() {
  state.steeringActive = false;
}

FollowMode followerMode() {
  return state.mode;
}

int straightPwm() {
  return cruisePwm;
}

bool setStraightPwm(int pwm) {
  if (pwm < CORNER_PWM || pwm > MAX_PWM) return false;
  cruisePwm = pwm;
  return true;
}

void resetFollower() {
  state = {};
  diagnostic = {};
}

const FollowerDiagnostic &followerDiagnostic() {
  return diagnostic;
}

FollowerPreview previewFollower(LineReading line, uint32_t now) {
  if (line.peak < LINE_PEAK) {
    resetFollowerPreview();
    return {};
  }
  // Run the same PID against a separate filter history, with the motors disarmed.
  const FollowState runningState = state;
  const FollowerDiagnostic runningDiagnostic = diagnostic;
  state = previewState;
  const float position = fabsf(line.position) < STEERING_DEADBAND ? 0.0f : line.position;
  const float error = INVERT_STEERING ? -position : position;
  const WheelCommand target = track(error, false, now);
  const FollowerPreview result{target, diagnostic};
  previewState = state;
  state = runningState;
  diagnostic = runningDiagnostic;
  return result;
}

void resetFollowerPreview() {
  previewState = {};
}
