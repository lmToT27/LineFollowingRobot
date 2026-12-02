#include <Arduino.h>
#include <stdio.h>
#include "RunTrace.h"
#include "Config.h"

#if defined(USBCON) && defined(USBD_USE_CDC)
namespace {
struct Sample {
  uint32_t timeUs;
  int16_t positionMilli;
  int16_t preferredMilli;
  int16_t left, right;
  uint8_t activeMask;
  FollowMode mode;
};

constexpr unsigned capacity = 1024;
Sample history[capacity];
unsigned next, count, remaining;
bool headerPending;
int runPwm = STRAIGHT_PWM;
uint32_t lastActiveUs, lossStreakUs, longestLossUs;
uint64_t activeSampleUs, lostUs;
int speedInput = -1;
bool invalidSpeed;
bool summaryPending;
char reply[64];

void readCommand(char ch) {
  if (speedInput >= 0) {
    if (ch == '\n' || ch == '\r') {
      if (!invalidSpeed && setStraightPwm(speedInput))
        snprintf(reply, sizeof(reply), "next_run_pwm=%d", speedInput);
      else
        snprintf(reply, sizeof(reply), "PWM range: %d..%d", CORNER_PWM, MAX_PWM);
      speedInput = -1;
    } else if (ch >= '0' && ch <= '9' && !invalidSpeed) {
      speedInput = speedInput * 10 + ch - '0';
      invalidSpeed = speedInput > MAX_PWM;
    } else {
      invalidSpeed = true;
    }
  } else if (ch == 'v') {
    speedInput = 0;
    invalidSpeed = false;
  } else if (ch == 's') {
    summaryPending = true;
  } else if (ch == 'd') {
    remaining = count;
    headerPending = true;
  }
}
}

void beginRunTrace() {
  SerialUSB.begin();
}

void resetRunTrace() {
  next = count = remaining = 0;
  headerPending = summaryPending = false;
  speedInput = -1;
  reply[0] = '\0';
  runPwm = straightPwm();
  activeSampleUs = lostUs = 0;
  lossStreakUs = longestLossUs = 0;
}

void recordRunSample(uint32_t now, uint32_t activeUs, const LineReading &line, WheelCommand applied) {
  const FollowMode mode = followerMode();
  if (count) {
    const Sample &last = history[(next + capacity - 1) % capacity];
    if (last.mode != FollowMode::Wait) {
      const uint32_t dt = activeUs - lastActiveUs;
      activeSampleUs += dt;
      if (last.activeMask == 0) {
        lostUs += dt;
        lossStreakUs += dt;
        longestLossUs = max(longestLossUs, lossStreakUs);
      } else {
        lossStreakUs = 0;
      }
    } else {
      lossStreakUs = 0;
      // Preserve the approach to a failed turn while the stationary car waits.
      if (mode == FollowMode::Wait) return;
    }
  }
  lastActiveUs = activeUs;
  history[next] = {now, int16_t(lroundf(line.position * 1000)),
                   int16_t(lroundf(line.preferredBranchPosition * 1000)), int16_t(applied.left),
                   int16_t(applied.right), line.activeMask, mode};
  next = (next + 1) % capacity;
  if (count < capacity) ++count;
}

// Called only while disarmed. Emit one row at a time so the switches stay responsive.
void pollRunTrace() {
  if (SerialUSB.available()) readCommand(char(SerialUSB.read()));
  if (SerialUSB.availableForWrite() < 64) return;
  if (reply[0]) {
    SerialUSB.println(reply);
    reply[0] = '\0';
    return;
  }
  if (summaryPending) {
    // Whole run, including samples overwritten in the trace ring.
    snprintf(reply, sizeof(reply), "pwm=%d ms=%lu blank_ms=%lu max_blank_ms=%lu", runPwm,
             (unsigned long)(activeSampleUs / 1000), (unsigned long)(lostUs / 1000),
             (unsigned long)(longestLossUs / 1000));
    summaryPending = false;
    return;
  }
  if (headerPending) {
    SerialUSB.println("micros,mask_hex,main_x1000,preferred_x1000,mode,pwm_l,pwm_r");
    headerPending = false;
    return;
  }
  if (!remaining) return;
  const Sample &s = history[(next + capacity - remaining) % capacity];
  const char *names[] = {"wait", "follow", "check_ahead", "coast_lost", "turn"};
  SerialUSB.print(s.timeUs);
  SerialUSB.print(',');
  SerialUSB.print(s.activeMask, HEX);
  SerialUSB.print(',');
  SerialUSB.print(s.positionMilli);
  SerialUSB.print(',');
  SerialUSB.print(s.preferredMilli);
  SerialUSB.print(',');
  SerialUSB.print(names[static_cast<unsigned>(s.mode)]);
  SerialUSB.print(',');
  SerialUSB.print(s.left);
  SerialUSB.print(',');
  SerialUSB.println(s.right);
  --remaining;
}
#else
void beginRunTrace() {}
void resetRunTrace() {}
void recordRunSample(uint32_t, uint32_t, const LineReading &, WheelCommand) {}
void pollRunTrace() {}
#endif
