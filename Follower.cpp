#include "Config.h"
#include "Follower.h"
#include "JunctionRoute.h"
#include <math.h>

namespace {
using Mode = FollowerMode;

struct FollowState {
  Mode mode;
  uint32_t modeStarted;
  uint32_t lastSteeringSample;
  uint32_t lastBothEdgesAt;
  int centeredSamples;
  int aheadSamples;
  int turnSide;
  int turnSamples;
  int rememberedTurn;
  int lastLineSide;
  float lastAbsError;
  float filteredError;
  float filteredRate;
  float integral;
  float curveSeverity;
  bool steeringActive;
  bool branchCooldown;
  bool hasSeenBothEdges;
  bool mustLeaveCenter;
  uint8_t sides;
};

FollowState state{};
JunctionRoute route;
FinishMark finishMark;

WheelCommand track(float error, bool capCornerSpeed, uint32_t now) {
  const float absError = fabsf(error);
  const float instantSeverity = constrain(
      (max(absError, state.steeringActive ? fabsf(state.filteredError) : 0.0f) - CURVE_START_ERROR) /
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

  const float adaptiveBase = float(STRAIGHT_PWM) -
                             float(STRAIGHT_PWM - CORNER_PWM) * state.curveSeverity;
  const float base = capCornerSpeed ? min(adaptiveBase, float(CORNER_PWM)) : adaptiveBase;

  const float reverseFrac = constrain(
      (absError - REVERSE_ASSIST_START) / (REVERSE_ASSIST_FULL - REVERSE_ASSIST_START),
      0.0f, 1.0f);
  const float minWheel = -reverseFrac * float(MAX_REVERSE_STEER_PWM);

  const float left = constrain(base + turn, minWheel, float(MAX_PWM));
  const float right = constrain(base - turn, minWheel, float(MAX_PWM));
  return {int(lroundf(left)), int(lroundf(right))};
}

void enterTurn(int dir, bool mustLeaveCenter = false) {
  state.rememberedTurn = dir;
  state.mode = Mode::Turn;
  state.centeredSamples = 0;
  state.mustLeaveCenter = mustLeaveCenter;
  state.steeringActive = false;
}

void chooseExit(bool forward) {
  const Exit dir = route.choose(state.sides | (forward ? exitBit(Forward) : 0));
  if (dir == NoExit) {
    state.mode = Mode::Stopped;
  } else if (dir == Forward) {
    state.mode = Mode::Follow;
    state.branchCooldown = true;
    state.steeringActive = false;
  } else {
    enterTurn(dir == Left ? -1 : 1, forward);
  }
}
}

WheelCommand updateFollower(LineReading line, uint32_t now) {
  if (state.mode == Mode::Stopped || state.mode == Mode::Finished) return {0, 0};
  const bool hasLine = line.peak >= LINE_PEAK;
  const float position = fabsf(line.position) < STEERING_DEADBAND ? 0.0f : line.position;
  const float error = INVERT_STEERING ? -position : position;
  const float absError = fabsf(error);
  const int width = hasLine ? (line.last - line.first + 1) : 0;
  const bool centered = hasLine && line.first >= 2 && line.first <= 4 &&
                        line.last >= 3 && line.last <= 5 &&
                        absError <= CENTER_ERROR_LIMIT;
  const bool clearCenter = centered && !line.outerLeft && !line.outerRight;
  const bool oneEdge = hasLine && (line.outerLeft != line.outerRight);
  const bool wideBar = hasLine && line.outerLeft && line.outerRight &&
                       line.clusterCount == 1;
  const bool splitWithoutCenter = line.outerLeft && line.outerRight &&
                                  (line.last < 3 || line.first > 4);
  const bool branchesBothSides = line.outerLeft && line.outerRight && !splitWithoutCenter;
  if (state.mode == Mode::Follow || state.mode == Mode::CheckAhead) {
    if (finishMark.update(wideBar, !hasLine, now, CORNER_CONFIRM_SAMPLES)) {
      state.mode = Mode::Finished;
      return {0, 0};
    }
  } else {
    finishMark.interrupt();
  }

  if (wideBar) {
    state.hasSeenBothEdges = true;
    state.lastBothEdgesAt = now;
    state.lastLineSide = 0;
  } else if (hasLine && !splitWithoutCenter) {
    state.lastAbsError = absError;
    if (oneEdge) {
      state.lastLineSide = line.outerRight ? 1 : -1;
      if (INVERT_STEERING) state.lastLineSide = -state.lastLineSide;
    } else if (clearCenter) {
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

  const bool cornerSignature =
      oneEdge && (width >= CORNER_WIDTH_MIN || (line.clusterCount >= 2 && centered));
  if (clearCenter) state.branchCooldown = false;

  int turnSide = 0;
  if (cornerSignature && !state.branchCooldown) {
    turnSide = line.outerRight ? 1 : -1;
    if (INVERT_STEERING) turnSide = -turnSide;
  }
  if (turnSide == 0 || turnSide != state.turnSide) state.turnSamples = 0;
  state.turnSide = turnSide;
  if (turnSide != 0 && state.turnSamples < CORNER_CONFIRM_SAMPLES) ++state.turnSamples;

  if (state.mode == Mode::Follow) {
    if (!hasLine) {
      state.mode = Mode::CoastLost;
      state.modeStarted = now;
      state.steeringActive = false;
    } else if (!state.branchCooldown && (branchesBothSides || state.turnSamples >= CORNER_CONFIRM_SAMPLES)) {
      state.mode = Mode::CheckAhead;
      state.modeStarted = now;
      state.rememberedTurn = turnSide;
      state.sides = branchesBothSides ? exitBit(Left) | exitBit(Right) :
                    exitBit(turnSide < 0 ? Left : Right);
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

      if (state.lastLineSide != 0) {
        enterTurn(state.lastLineSide);
      } else {
        route.deadEnd();
        enterTurn(1);
      }
    }
  }

  if (state.mode == Mode::CheckAhead) {
    if (branchesBothSides) state.sides = exitBit(Left) | exitBit(Right);
    if (wideBar) {
      state.aheadSamples = 0;
      state.steeringActive = false;
      return {CORNER_PWM, CORNER_PWM};
    }
    const bool lineAhead = hasLine && line.first <= 4 && line.last >= 3 &&
                           absError <= CENTER_ERROR_LIMIT;
    if (clearCenter) state.aheadSamples = max(state.aheadSamples, 0) + 1;
    else if (!lineAhead) state.aheadSamples = min(state.aheadSamples, 0) - 1;
    else state.aheadSamples = 0;

    if (state.aheadSamples >= CORNER_CONFIRM_SAMPLES) {
      chooseExit(true);
    } else if (state.aheadSamples <= -CORNER_CONFIRM_SAMPLES) {
      chooseExit(false);
    } else if (now - state.modeStarted >= TURN_ADVANCE_LIMIT_US) {
      // Exit cleanly on timeout so persistent wide/branched marks never deadlock.
      // A centered trace can confirm forward progress. A white sample must
      // still complete loss confirmation (also used by the finish detector).
      if (lineAhead) chooseExit(true);
      else return {CORNER_PWM, CORNER_PWM};
    } else {
      if (lineAhead) return track(error, true, now);
      // Keep turning toward the observed branch during loss confirmation.
      if (state.sides == (exitBit(Left) | exitBit(Right))) return {CORNER_PWM, CORNER_PWM};
      const int pivot = state.rememberedTurn * CORNER_PIVOT_CATCH_PWM;
      return {pivot, -pivot};
    }
  }

  if (state.mode == Mode::Stopped) return {0, 0};
  if (state.mode == Mode::Turn) {
    if (!clearCenter) state.mustLeaveCenter = false;
    state.centeredSamples = clearCenter && !state.mustLeaveCenter ? state.centeredSamples + 1 : 0;
    if (state.centeredSamples >= CORNER_CENTER_SAMPLES) {
      state.mode = Mode::Follow;
      state.steeringActive = false;
      state.branchCooldown = true;
    } else {
      const int mag = (hasLine && absError <= 0.45f)
                          ? CORNER_PIVOT_CATCH_PWM
                          : CORNER_PIVOT_PWM;
      const int pivot = state.rememberedTurn * mag;
      return {pivot, -pivot};
    }
  }

  // In Follow mode: hold straight and slow down across wide T/crossroad bars.
  if (wideBar || splitWithoutCenter) {
    state.steeringActive = false;
    return {CORNER_PWM, CORNER_PWM};
  }
  return track(error, false, now);
}

FollowerMode followerMode() { return state.mode; }

void notifyFollowerPaused() {
  state.steeringActive = false;
  finishMark.interrupt();
}

void resetFollower() {
  state = {};
  route.reset();
  finishMark.interrupt();
}

void beginFollowerRun(MarkRun kind) { finishMark.begin(kind); }
bool finishMarkReady() { return finishMark.ready(); }
