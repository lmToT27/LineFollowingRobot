#include "Config.h"
#include "Follower.h"
#include <math.h>

namespace {
enum class Mode { Wait, Follow, Recover, Fault };
enum class Fault { None, RecoveryTimeout };
struct FollowState {
  Mode mode;
  Fault fault;
  uint32_t lastSample, modeStarted, candidateStarted, recoveredAt, lastSideAt;
  uint32_t edgeHintAt;
  uint32_t straightSince;
  int lastSide, searchSide, candidateSamples, lostSamples;
  int edgeHintSide, hintCandidateSide, hintSamples;
  float errorMm, rateMmS, integralPwm, severity, lastObservedMm;
  float pTerm, dTerm;
  bool active, candidateActive, settling, searchSideKnown, searchSideLocked, straightActive;
  WheelCommand lastTrack;
};
FollowState state{};

bool recentEdgeHint(uint32_t now, uint32_t memoryUs = EDGE_PREVIEW_MEMORY_US) {
  return state.edgeHintSide != 0 && now - state.edgeHintAt <= memoryUs;
}

float lineErrorMm(LineReading line) {
  const float position = INVERT_STEERING ? -line.position : line.position;
  const float mm = position * SENSOR_MM_PER_POSITION;
  return fabsf(mm) < STEERING_DEADBAND_MM ? 0.0f : mm;
}

WheelCommand track(float errorMm, bool slow, uint32_t now) {
  const uint32_t elapsed = state.active ? max(now - state.lastSample, 1U) : CONTROL_PERIOD_US;
  const float dtUs = float(min(elapsed, CONTROL_PERIOD_US * 4U));
  if (!state.active) {
    state.errorMm = errorMm;
    state.rateMmS = 0;
    state.integralPwm = 0;
    state.active = true;
  } else {
    const float change = dtUs / (ERROR_FILTER_TAU_US + dtUs) * (errorMm - state.errorMm);
    state.errorMm += change;
    const float rate = change * 1e6f / float(elapsed);
    state.rateMmS += dtUs / (RATE_FILTER_TAU_US + dtUs) * (rate - state.rateMmS);
  }
  state.lastSample = now;

  const float offset = max(fabsf(errorMm), fabsf(state.errorMm));
  const float curveRange = CURVE_FULL_MM - CURVE_START_MM;
  const float positionSeverity = constrain((offset - CURVE_START_MM) / curveRange, 0.0f, 1.0f);
  const float rateSeverity = constrain(fabsf(state.rateMmS) / CURVE_FULL_RATE_MM_S, 0.0f, 1.0f);
  const float severity = max(positionSeverity, rateSeverity);

  // The straight-line speed stays available only while the stripe is stable.
  const float outwardRate = errorMm * state.rateMmS > 0.0f ? fabsf(state.rateMmS) : 0.0f;
  const float projectedOffset = offset + CURVE_PREVIEW_SECONDS * outwardRate;
  const float fastRisk = constrain((projectedOffset - STEERING_DEADBAND_MM) /
      (FAST_SPEED_TAPER_MM - STEERING_DEADBAND_MM), 0.0f, 1.0f);
  const float speedSeverity = slow ? 1.0f : max(severity, fastRisk);
  const float tau = speedSeverity > state.severity ? CURVE_BRAKE_TAU_US : CURVE_RECOVER_TAU_US;
  state.severity += dtUs / (tau + dtUs) * (speedSeverity - state.severity);
  const float adaptiveBase = float(STRAIGHT_PWM) - float(STRAIGHT_PWM - CORNER_PWM) * state.severity;
  const float base = slow ? min(adaptiveBase, float(CORNER_PWM)) : adaptiveBase;

  // Direct position PD, with gains in PWM/mm and PWM*s/mm. Sensor lookahead
  // is not a measured heading or a waypoint: it must not weaken steering here.
  const float kp = LINE_KP_CENTER + (LINE_KP_EDGE - LINE_KP_CENTER) * severity;
  const float kd = LINE_KD_CENTER + (LINE_KD_EDGE - LINE_KD_CENTER) * severity;
  state.pTerm = kp * state.errorMm;
  state.dTerm = kd * state.rateMmS;
  const float pd = state.pTerm + state.dTerm;
  const float reverse = constrain((fabsf(errorMm) - REVERSE_ASSIST_START_MM) /
      (REVERSE_ASSIST_FULL_MM - REVERSE_ASSIST_START_MM), 0.0f, 1.0f);
  const float minWheel = -reverse * float(MAX_REVERSE_STEER_PWM);
  const float correctionLimit = base - minWheel;

  // I defaults to zero until a repeatable steady bias is measured. If enabled,
  // integrate in PWM units and freeze additions that deepen motor saturation.
  if (LINE_KI <= 0 || errorMm == 0 || errorMm * state.integralPwm < 0)
    state.integralPwm *= LINE_KI <= 0 ? 0.0f : 8000.0f / (8000.0f + dtUs);
  else {
    const float candidate = constrain(state.integralPwm + LINE_KI * errorMm * dtUs * 1e-6f,
                                      -INTEGRAL_MAX_PWM, INTEGRAL_MAX_PWM);
    if (fabsf(pd + candidate) <= correctionLimit || (pd + candidate) * (candidate - state.integralPwm) < 0)
      state.integralPwm = candidate;
  }
  float correction = constrain(pd + state.integralPwm, -correctionLimit, correctionLimit);
  // D may countersteer near center; a clearly offset visible stripe must never
  // cause an active turn AWAY from its observed side.
  if (fabsf(errorMm) >= STEERING_SIGN_GUARD_MM && correction * errorMm < 0)
    correction = constrain(LINE_KP_CENTER * errorMm, -correctionLimit, correctionLimit);

  // Hold the outside wheel at base and reduce the inside wheel. The former
  // base +/- turn mixer doubled the outside speed exactly when turning hardest.
  const float left = constrain(base - max(-correction, 0.0f), minWheel, float(MAX_PWM));
  const float right = constrain(base - max(correction, 0.0f), minWheel, float(MAX_PWM));
  state.lastTrack = {int(lroundf(left)), int(lroundf(right))};
  return state.lastTrack;
}

bool stableLine(bool present, uint32_t now, uint32_t duration) {
  if (!present) {
    state.candidateActive = false;
    state.candidateSamples = 0;
    return false;
  }
  if (!state.candidateActive) {
    state.candidateActive = true;
    state.candidateStarted = now;
    state.candidateSamples = 0;
  }
  ++state.candidateSamples;
  return state.candidateSamples >= LINE_REACQUIRE_SAMPLES && now - state.candidateStarted >= duration;
}

void resumeFollow(uint32_t now, float errorMm) {
  state.mode = Mode::Follow;
  state.fault = Fault::None;
  state.active = false;
  state.lostSamples = 0;
  state.candidateActive = false;
  state.settling = true;
  state.recoveredAt = now;
  state.lastObservedMm = errorMm;
  state.edgeHintSide = state.hintCandidateSide = state.hintSamples = 0;
  state.straightActive = false;
  if (fabsf(errorMm) >= LINE_WIDTH_MM * 0.5f) {
    state.lastSide = errorMm > 0 ? 1 : -1;
    state.lastSideAt = now;
  }
}

void enterRecovery(uint32_t now) {
  const bool recentSide = state.lastSide != 0 && now - state.lastSideAt <= LINE_SIDE_MEMORY_US;
  const bool offset = fabsf(state.lastObservedMm) >= LINE_WIDTH_MM * 0.5f;
  state.searchSideLocked = recentEdgeHint(now);
  state.searchSideKnown = state.searchSideLocked || recentSide || offset;
  state.searchSide = state.searchSideLocked ? state.edgeHintSide : (recentSide ? state.lastSide :
      (offset ? (state.lastObservedMm > 0 ? 1 : -1) : JUNCTION_TIE_BREAK_DIR));
  state.mode = Mode::Recover;
  state.modeStarted = now;
  state.active = false;
  state.candidateActive = false;
}
}

WheelCommand updateFollower(LineReading line, uint32_t now, float forwardTravelMm) {
  // Kept for diagnostic/API compatibility. A scalar PWM-derived distance does
  // not justify a 145 mm blind advance, particularly after starting to rotate.
  (void)forwardTravelMm;
  const bool hasLine = line.peak >= LINE_PEAK;
  const bool bothEdges = hasLine && line.outerLeft && line.outerRight;
  const float errorMm = lineErrorMm(line);
  const int width = hasLine ? line.last - line.first + 1 : 0;
  const bool centeredStripe = hasLine && !bothEdges && width <= MAX_NARROW_LINE_SENSORS &&
      line.first <= 4 && line.last >= 3 && fabsf(errorMm) <= CENTER_ERROR_LIMIT_MM;

  if (state.mode == Mode::Fault) {
    if (stableLine(centeredStripe, now, STOPPED_LINE_RESUME_US)) {
      resumeFollow(now, errorMm);
      return track(errorMm, true, now);
    }
    return {0, 0};
  }
  if (state.settling && now - state.recoveredAt >= LINE_RECOVERY_SETTLE_US) state.settling = false;
  const bool oneEdge = hasLine && (line.outerLeft != line.outerRight);
  const bool centralCluster = hasLine && line.first <= 4 && line.last >= 3;
  const bool preview = oneEdge && (width > MAX_NARROW_LINE_SENSORS ||
      (line.clusterCount >= 2 && centralCluster));
  if (state.mode == Mode::Follow || state.mode == Mode::Wait) {
    int side = preview ? (line.outerRight ? 1 : -1) : 0;
    if (INVERT_STEERING) side = -side;
    if (side && errorMm * side < -STEERING_SIGN_GUARD_MM) side = 0;
    if (side != state.hintCandidateSide) state.hintSamples = 0;
    state.hintCandidateSide = side;
    if (side) {
      if (state.hintSamples < EDGE_PREVIEW_CONFIRM_SAMPLES) ++state.hintSamples;
      if (state.hintSamples >= EDGE_PREVIEW_CONFIRM_SAMPLES) {
        state.edgeHintSide = side;
        state.edgeHintAt = now;
      }
    } else state.hintSamples = 0;
    if (recentEdgeHint(now) && errorMm * state.edgeHintSide < -STEERING_SIGN_GUARD_MM)
      state.edgeHintSide = 0;
    const bool clearStraight = hasLine && !line.outerLeft && !line.outerRight &&
        line.clusterCount == 1 && width <= MAX_NARROW_LINE_SENSORS && fabsf(errorMm) <= STEERING_DEADBAND_MM;
    if (recentEdgeHint(now) && clearStraight) {
      if (!state.straightActive) { state.straightActive = true; state.straightSince = now; }
      if (now - state.straightSince >= EDGE_PREVIEW_CLEAR_STRAIGHT_US) state.edgeHintSide = 0;
    } else state.straightActive = false;
  }
  if (hasLine && !bothEdges) {
    state.lastObservedMm = errorMm;
    if (fabsf(errorMm) >= LINE_WIDTH_MM * 0.5f || line.outerLeft != line.outerRight) {
      state.lastSide = fabsf(errorMm) >= LINE_WIDTH_MM * 0.5f ? (errorMm > 0 ? 1 : -1) :
          (line.outerRight ? 1 : -1);
      if (fabsf(errorMm) < LINE_WIDTH_MM * 0.5f && INVERT_STEERING) state.lastSide = -state.lastSide;
      state.lastSideAt = now;
    }
  }
  if (state.mode == Mode::Wait) {
    if (!hasLine || bothEdges) return {0, 0};
    state.mode = Mode::Follow;
  }
  if (state.mode == Mode::Follow && !hasLine) {
    if (++state.lostSamples < LINE_LOSS_CONFIRM_SAMPLES) return track(state.errorMm, true, now);
    enterRecovery(now);
  }
  if (state.mode == Mode::Recover) {
    const uint32_t age = now - state.modeStarted;
    const uint32_t timeout = state.searchSideLocked ? SHARP_RECOVERY_TIMEOUT_US : LINE_RECOVERY_TIMEOUT_US;
    const bool candidateVisible = hasLine && !bothEdges;
    const bool acquired = stableLine(candidateVisible, now, LINE_REACQUIRE_CONFIRM_US);
    const bool startedInTime = state.candidateActive &&
        state.candidateStarted - state.modeStarted < timeout;
    if (acquired && startedInTime) {
      resumeFollow(now, errorMm);
      return track(errorMm, true, now);
    }
    // A candidate seen just before the deadline gets only its confirmation
    // interval, never a fresh search budget. Avoid stopping on a newly found line.
    const bool confirming = candidateVisible && startedInTime && age < timeout + LINE_REACQUIRE_CONFIRM_US;
    if (age >= timeout && !confirming) {
      state.mode = Mode::Fault;
      state.fault = Fault::RecoveryTimeout;
      state.candidateActive = false;
      return {0, 0};
    }
    if (candidateVisible) return track(errorMm, true, now);
    state.active = false;
    const uint32_t hold = state.searchSideLocked ? 0 : LINE_LOSS_HOLD_US;
    if (age < hold) {
      WheelCommand held = state.lastTrack;
      const int magnitude = max(abs(held.left), abs(held.right));
      if (magnitude > CORNER_PWM) {
        held.left = held.left * CORNER_PWM / magnitude;
        held.right = held.right * CORNER_PWM / magnitude;
      }
      return held;
    }
    const uint32_t searchAt = state.searchSideKnown ? hold : LINE_LOSS_UNKNOWN_WAIT_US;
    if (age < searchAt) return {0, 0};
    const int side = state.searchSideLocked || age - searchAt < LINE_RECOVERY_FIRST_SWEEP_US ?
        state.searchSide : -state.searchSide;
    return {side * RECOVERY_PIVOT_PWM, -side * RECOVERY_PIVOT_PWM};
  }
  state.lostSamples = 0;
  if (bothEdges) {
    state.active = false;
    state.integralPwm = 0;
    state.lastTrack = {CORNER_PWM, CORNER_PWM};
    return state.lastTrack;
  }
  // A wide, oblique stripe is still a usable position observation. Do not
  // classify it as a scripted corner or replace its sign with a default turn.
  return track(errorMm, state.settling || preview || recentEdgeHint(now, EDGE_PREVIEW_BRAKE_MEMORY_US), now);
}

void notifyFollowerPaused() { state.active = false; }
void resetFollower() { state = {}; }
WheelCommand previewFollower(LineReading line, uint32_t now, bool slow) {
  if (line.peak < LINE_PEAK || (line.outerLeft && line.outerRight)) {
    state.active = false;
    state.pTerm = state.dTerm = state.integralPwm = 0;
    return {0, 0};
  }
  return track(lineErrorMm(line), slow, now);
}
FollowerDiagnostic followerDiagnostic() {
  static const char *const modes[] = {"WAIT", "FOLLOW", "RECOVER", "FAULT"};
  return {modes[int(state.mode)], state.fault == Fault::None ? "NONE" : "RECOVERY_TIMEOUT",
          state.errorMm, state.rateMmS, state.pTerm, state.integralPwm, state.dTerm,
          state.severity, 0.0f, state.mode == Mode::Recover ? state.searchSide : state.lastSide};
}
