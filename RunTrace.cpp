#include <Arduino.h>
#include <stdio.h>
#include "RunTrace.h"
#include "Config.h"

#if defined(USBCON) && defined(USBD_USE_CDC)
namespace {
struct Sample {
  uint32_t timeUs, loopUs;
  float position;
  WheelCommand target, applied;
  FollowerDiagnostic control;
  uint8_t activeMask;
  FollowMode mode;
};

// Print supplies fixed-decimal formatting without enabling printf float support.
// Keep a whole row until USB has room, then enqueue only the available bytes.
class TraceLine : public Print {
public:
  char data[512];
  size_t length = 0, offset = 0;
  bool overflow = false;

  size_t write(uint8_t ch) override {
    if (length >= sizeof(data)) {
      overflow = true;
      return 0;
    }
    data[length++] = char(ch);
    return 1;
  }
  void clear() {
    length = offset = 0;
    overflow = false;
  }
  void sendAvailable() {
    if (overflow) {
      clear();
      return;
    }
    const int room = SerialUSB.availableForWrite();
    if (room <= 0 || !length) return;
    const size_t portion = min(length - offset, size_t(room));
    offset += SerialUSB.write(reinterpret_cast<const uint8_t *>(data + offset), portion);
    if (offset == length) clear();
  }
};

constexpr unsigned capacity = 1024;
Sample history[capacity];
TraceLine output;
unsigned next, count, remaining;
bool headerPending, summaryPending;
bool liveEnabled = true, wasConnected;
bool calibrationRequested;
uint32_t lastLiveUs;
int runPwm = STRAIGHT_PWM;
uint32_t lastActiveUs, lossStreakUs, longestLossUs;
uint64_t activeSampleUs, lostUs;
int speedInput = -1;
bool invalidSpeed;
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
  } else if (ch == 'c') {
    calibrationRequested = true;
    snprintf(reply, sizeof(reply), "CALIBRATING: sweep all 8 sensors over white and black");
  } else if (ch == 'v') {
    speedInput = 0;
    invalidSpeed = false;
  } else if (ch == 's') {
    summaryPending = true;
  } else if (ch == 'd') {
    remaining = count;
    headerPending = true;
    liveEnabled = false;
  } else if (ch == 'x') {
    liveEnabled = !liveEnabled;
    snprintf(reply, sizeof(reply), "live=%s", liveEnabled ? "on" : "off");
  }
}

void formatSample(const Sample &s, uint8_t calibrationMode, bool preview, bool paused) {
  const char *modes[] = {"WAIT", "FOLLOW", "CHECK_AHEAD", "COAST_LOST", "TURN"};
  const char *calibration[] = {"OFF", "CALIBRATING", "READY", "FAILED"};
  const FollowerDiagnostic &c = s.control;
  output.print("us="); output.print(s.timeUs);
  output.print(" dt="); output.print(s.loopUs);
  output.print(" cal="); output.print(calibration[calibrationMode]);
  output.print(" src="); output.print(preview ? "PREVIEW" : "RUN");
  output.print(" mode="); output.print(modes[unsigned(s.mode)]);
  output.print(" paused="); output.print(paused ? 1 : 0);
  output.print(" bits=");
  for (unsigned i = 0; i < SENSOR_COUNT; ++i) {
    output.print((s.activeMask & (1U << i)) ? '1' : '0');
  }
  output.print(" lineErr="); output.print(s.position, 3);
  output.print(" set=0");
  if (c.pidActive) {
    output.print(" err="); output.print(c.error, 3);
    output.print(" ef="); output.print(c.filteredError, 3);
    output.print(" rate="); output.print(c.filteredRate, 4);
    output.print(" Kp="); output.print(c.kp, 3);
    output.print(" Kd="); output.print(c.kd, 3);
    output.print(" P="); output.print(c.p, 3);
    output.print(" I="); output.print(c.i, 3);
    output.print(" D="); output.print(c.d, 3);
    output.print(" sum="); output.print(c.correction, 3);
    output.print(" steer="); output.print(c.steering, 3);
    output.print(" base="); output.print(c.base, 3);
  } else {
    output.print(" pid=off");
  }
  output.print(" wantL="); output.print(s.target.left);
  output.print(" wantR="); output.print(s.target.right);
  output.print(" outL="); output.print(s.applied.left);
  output.print(" outR="); output.print(s.applied.right);
  output.print(" diffWant="); output.print((s.target.left - s.target.right) * 0.5f, 1);
  output.print(" diffOut="); output.print((s.applied.left - s.applied.right) * 0.5f, 1);
  output.println();
}
}

void beginRunTrace() {
  SerialUSB.begin();
}

bool takeTraceCalibrationRequest() {
  const bool requested = calibrationRequested;
  calibrationRequested = false;
  return requested;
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

void recordRunSample(uint32_t now, uint32_t activeUs, const LineReading &line,
                     WheelCommand target, WheelCommand applied, const FollowerDiagnostic &control) {
  const FollowMode mode = followerMode();
  uint32_t loopUs = 0;
  if (count) {
    const Sample &last = history[(next + capacity - 1) % capacity];
    loopUs = now - last.timeUs;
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
      if (mode == FollowMode::Wait) return;
    }
  }
  lastActiveUs = activeUs;
  history[next] = {now, loopUs, line.position, target, applied, control, line.activeMask, mode};
  next = (next + 1) % capacity;
  if (count < capacity) ++count;
}

void publishLiveTrace(uint32_t now, uint32_t loopUs, uint8_t calibrationMode, bool preview,
                      bool paused, const LineReading &line, WheelCommand target,
                      WheelCommand applied, const FollowerDiagnostic &control) {
  if (!SerialUSB.dtr() || !liveEnabled || !wasConnected || output.length ||
      headerPending || remaining || summaryPending || reply[0] ||
      now - lastLiveUs < 100000U) return;
  lastLiveUs = now;
  const Sample sample{now, loopUs, line.position, target, applied, control,
                      line.activeMask, followerMode()};
  formatSample(sample, calibrationMode, preview, paused);
}

void pollRunTrace(bool allowCommands) {
  if (!SerialUSB.dtr()) {
    wasConnected = false;
    speedInput = -1;
    output.clear();
    return;
  }
  if (!wasConnected) {
    wasConnected = true;
    output.print("# bits=PA7..PA0, 1=black, 0=white after calibration; ");
    output.print("set=0; want=calculated PWM; out=driver command; ");
    output.println("c calibrates; x live on/off; d history; s summary; v145 cruise (disarmed)");
  }
  if (SerialUSB.available()) {
    const char ch = char(SerialUSB.read());
    if (allowCommands) readCommand(ch);
  }
  if (output.length) {
    output.sendAvailable();
    return;
  }
  if (reply[0]) {
    output.println(reply);
    reply[0] = '\0';
  } else if (summaryPending) {
    snprintf(reply, sizeof(reply), "pwm=%d ms=%lu blank_ms=%lu max_blank_ms=%lu", runPwm,
             (unsigned long)(activeSampleUs / 1000), (unsigned long)(lostUs / 1000),
             (unsigned long)(longestLossUs / 1000));
    summaryPending = false;
  } else if (headerPending) {
    output.print("# Recorded control ticks, bits left to right, ");
    output.println("diffWant=(wantL-wantR)/2, diffOut=(outL-outR)/2");
    headerPending = false;
  } else if (remaining) {
    const Sample &s = history[(next + capacity - remaining) % capacity];
    formatSample(s, 2, false, false);
    --remaining;
  }
  output.sendAvailable();
}
#else
void beginRunTrace() {}
bool takeTraceCalibrationRequest() { return false; }
void resetRunTrace() {}
void recordRunSample(uint32_t, uint32_t, const LineReading &,
                     WheelCommand, WheelCommand, const FollowerDiagnostic &) {}
void publishLiveTrace(uint32_t, uint32_t, uint8_t, bool, bool, const LineReading &,
                      WheelCommand, WheelCommand, const FollowerDiagnostic &) {}
void pollRunTrace(bool) {}
#endif
