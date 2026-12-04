#include "Config.h"
#include "Diagnostics.h"
#include "Follower.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
DiagnosticMode operation = DIAGNOSTIC_BOOT_OBSERVE ? DiagnosticMode::Observe : DiagnosticMode::Follow;
bool resetRequested, connectedBefore;
bool switchBefore, switchLineBefore, offlinePulseArmed, pulseFromSwitch;
bool offlineOffTracking;
uint32_t offlineOffSince;
WheelCommand pulse{};
uint32_t pulseStarted, pulseDuration, lastReport, dropped;
char command[80], marker[8] = "none", response[160];
size_t commandLength;
bool discardCommand;
char transmit[768];
size_t transmitLength, transmitOffset;
const char *lastMode;

const char *operationName() {
  switch (operation) {
    case DiagnosticMode::Observe: return "observe";
    case DiagnosticMode::Follow: return "follow";
    case DiagnosticMode::Pulse: return "pulse";
    default: return "bench";
  }
}

void selectOperation(DiagnosticMode value) {
  operation = value;
  resetRequested = true;
  if (value != DiagnosticMode::Pulse) pulseFromSwitch = false;
}

void reply(const char *message) {
  snprintf(response, sizeof(response), "#%s\n", message);
}

bool parsePulse(const char *text, long &l, long &r, long &duration) {
  long values[3];
  for (int i = 0; i < 3; ++i) {
    if (i > 0 && *text != ' ') return false;
    char *end;
    errno = 0;
    values[i] = strtol(text, &end, 10);
    if (end == text || errno == ERANGE) return false;
    text = end;
  }
  while (*text == ' ') ++text;
  if (*text != '\0' || values[0] < -DIAGNOSTIC_PULSE_MAX_PWM || values[0] > DIAGNOSTIC_PULSE_MAX_PWM ||
      values[1] < -DIAGNOSTIC_PULSE_MAX_PWM || values[1] > DIAGNOSTIC_PULSE_MAX_PWM || values[2] < 50 ||
      values[2] > long(DIAGNOSTIC_PULSE_MAX_MS)) return false;
  l = values[0]; r = values[1]; duration = values[2];
  return true;
}

int calibrationRow = -1;
void executeCommand(uint32_t now, bool motorAllowed) {
  if (strcmp(command, "observe") == 0 || strcmp(command, "stop") == 0) {
    selectOperation(DiagnosticMode::Observe);
    reply("observe: motors disabled");
  } else if (strcmp(command, "follow") == 0) {
    if (switchBefore) reply("error: turn SW3 OFF before USB follow command");
    else {
      selectOperation(DiagnosticMode::Follow);
      reply("follow: physical motor switch and valid calibration required");
    }
  } else if (strncmp(command, "pulse ", 6) == 0) {
    long l, r, duration;
    if (!parsePulse(command + 6, l, r, duration)) {
      reply("error: pulse LEFT RIGHT MS; PWM within +/-110; duration 50..3000 ms");
    } else if (!motorAllowed) {
      reply("error: pulse rejected; confirm motor switch OFF then ON first");
    } else if (switchBefore) {
      reply("error: turn SW3 OFF before USB motor commands");
    } else {
      pulse = {int(l), int(r)};
      pulseStarted = now;
      pulseDuration = uint32_t(duration);
      selectOperation(DiagnosticMode::Pulse);
      pulseFromSwitch = false;
      reply("pulse started; observe/stop or motor switch OFF cancels");
    }
  } else if (strncmp(command, "mark ", 5) == 0) {
    const char *label = command + 5;
    if (strcmp(label, "none") && strcmp(label, "white") && strcmp(label, "black") &&
        strcmp(label, "left") && strcmp(label, "center") && strcmp(label, "right")) {
      reply("error: mark none|white|black|left|center|right");
    } else {
      snprintf(marker, sizeof(marker), "%s", label);
      reply("marker updated");
    }
  } else if (strcmp(command, "cal") == 0) {
    calibrationRow = 0;
    reply("cal,index,raw,min,max,span; calibrate using SW1 and sweep all eyes over black/white");
  } else if (strcmp(command, "help") == 0) {
    reply("commands: observe | follow | pulse LEFT RIGHT MS | mark LABEL | cal | help; SW4 always gates motors");
  } else if (commandLength != 0) {
    reply("error: unknown command; type help");
  }
}

void queueHeader() {
  const int length = snprintf(transmit, sizeof(transmit),
      "#robot_diag_v3_direct_PD_preview; no blind advance; SW3 offline tests\n"
      "ms,dt_us,op,mode,fault,mark,line_mode,cal,motor_allowed,paused,error_um,peak,first,last,clusters,edge_l,edge_r,"
      "target_l,target_r,applied_l,applied_r,filtered_um,rate_mm_s,p_x100,i_x100,d_x100,severity,advance_mm,turn_side,dropped,"
      "raw0,raw1,raw2,raw3,raw4,raw5,raw6,raw7,s0,s1,s2,s3,s4,s5,s6,s7\n");
  transmitLength = size_t(length);
  transmitOffset = 0;
}

void flushTransmit() {
  if (transmitOffset >= transmitLength) return;
  const int available = Serial.availableForWrite();
  if (available <= 0) return;
  const size_t count = min(size_t(32), min(size_t(available), transmitLength - transmitOffset));
  transmitOffset += Serial.write(reinterpret_cast<const uint8_t *>(transmit + transmitOffset), count);
}
}

void beginDiagnostics() {
  Serial.begin(115200);
}

void pollDiagnostics(uint32_t nowMs, bool motorAllowed, bool diagnosticSwitch, bool lineSwitch) {
  if (diagnosticSwitch != switchBefore ||
      (diagnosticSwitch && lineSwitch != switchLineBefore)) {
    selectOperation(diagnosticSwitch ? (lineSwitch ? DiagnosticMode::Bench : DiagnosticMode::Observe) :
                                      DiagnosticMode::Follow);
    offlinePulseArmed = false;
    offlineOffTracking = false;
  }
  switchBefore = diagnosticSwitch;
  switchLineBefore = lineSwitch;
  if (diagnosticSwitch && !lineSwitch) {
    if (!motorAllowed) {
      if (!offlineOffTracking) {
        offlineOffTracking = true;
        offlineOffSince = nowMs;
      }
      if (nowMs - offlineOffSince >= 20) offlinePulseArmed = true;
    } else if (offlinePulseArmed) {
      pulse = {OFFLINE_TEST_PWM, OFFLINE_TEST_PWM};
      pulseStarted = nowMs;
      pulseDuration = OFFLINE_TEST_MS;
      selectOperation(DiagnosticMode::Pulse);
      pulseFromSwitch = true;
      offlinePulseArmed = false;
    }
    if (motorAllowed) offlineOffTracking = false;
  }
  const bool connected = bool(Serial);
  if (operation == DiagnosticMode::Pulse &&
      ((!connected && !pulseFromSwitch) || !motorAllowed || nowMs - pulseStarted >= pulseDuration)) {
    selectOperation(DiagnosticMode::Observe);
    reply("pulse ended");
  }
  if (!connected) {
    connectedBefore = false;
    commandLength = 0;
    discardCommand = false;
    return;
  }
  if (!connectedBefore) {
    connectedBefore = true;
    queueHeader();
  }
  // Both RX and TX have a fixed per-loop budget; never wait for the host.
  for (int i = 0; i < 16 && Serial.available(); ++i) {
    const char ch = char(Serial.read());
    if (ch == '\r') continue;
    if (ch == '\n') {
      if (!discardCommand) {
        command[commandLength] = '\0';
        executeCommand(nowMs, motorAllowed);
      } else reply("error: command too long");
      commandLength = 0;
      discardCommand = false;
    } else if (commandLength < sizeof(command) - 1 && !discardCommand) {
      command[commandLength++] = ch;
    } else discardCommand = true;
  }
  flushTransmit();
}

DiagnosticMode diagnosticMode() { return operation; }
bool takeDiagnosticReset() {
  const bool value = resetRequested;
  resetRequested = false;
  return value;
}
WheelCommand diagnosticPulseTarget() { return pulse; }
void cancelDiagnosticPulse() {
  if (operation == DiagnosticMode::Pulse) {
    selectOperation(DiagnosticMode::Observe);
    reply("pulse cancelled by obstacle");
  }
}

void publishDiagnostics(uint32_t nowMs, uint32_t elapsedUs, int lineMode,
                        bool motorAllowed, bool paused, LineReading line,
                        WheelCommand target) {
  if (!Serial) return;
  const FollowerDiagnostic f = followerDiagnostic();
  const bool due = nowMs - lastReport >= DIAGNOSTIC_PERIOD_MS;
  if (due) lastReport = nowMs;
  if (transmitOffset < transmitLength) {
    if (due) ++dropped;
    return;
  }
  if (response[0]) {
    transmitLength = size_t(snprintf(transmit, sizeof(transmit), "%s", response));
    response[0] = '\0';
  } else if (calibrationRow >= 0) {
    const LineSensorDiagnostic sensor = lineSensorDiagnostic(calibrationRow);
    transmitLength = size_t(snprintf(transmit, sizeof(transmit), "#cal,%d,%d,%d,%d,%d\n",
        calibrationRow, sensor.raw, sensor.minimum, sensor.maximum, sensor.maximum - sensor.minimum));
    if (++calibrationRow == SENSOR_COUNT) calibrationRow = -1;
  } else {
    if (!due && lastMode == f.mode) return;
    const WheelCommand applied = appliedDrive();
    int length = snprintf(transmit, sizeof(transmit),
        "%lu,%lu,%s,%s,%s,%s,%d,%d,%d,%d,%ld,%ld,%d,%d,%d,%d,%d,%d,%d,%d,%d,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%d,%lu",
        static_cast<unsigned long>(nowMs), static_cast<unsigned long>(elapsedUs), operationName(), f.mode, f.fault, marker,
        lineMode, int(lineCalibrationValid()), int(motorAllowed), int(paused),
        lroundf(line.position * SENSOR_MM_PER_POSITION * 1000), lroundf(line.peak * 1000),
        line.first, line.last, line.clusterCount, int(line.outerLeft), int(line.outerRight),
        target.left, target.right, applied.left, applied.right, lroundf(f.filteredErrorMm * 1000),
        lroundf(f.rateMmS), lroundf(f.proportional * 100), lroundf(f.integral * 100),
        lroundf(f.derivative * 100), lroundf(f.severity * 1000), lroundf(f.cornerTravelMm), f.turnSide,
        static_cast<unsigned long>(dropped));
    for (int i = 0; i < SENSOR_COUNT && length > 0 && size_t(length) < sizeof(transmit); ++i)
      length += snprintf(transmit + length, sizeof(transmit) - size_t(length), ",%d", lineSensorDiagnostic(i).raw);
    for (int i = 0; i < SENSOR_COUNT && length > 0 && size_t(length) < sizeof(transmit); ++i)
      length += snprintf(transmit + length, sizeof(transmit) - size_t(length), ",%ld", lroundf(lineSensorDiagnostic(i).strength * 1000));
    if (length <= 0 || size_t(length) + 1 >= sizeof(transmit)) { ++dropped; return; }
    transmit[length++] = '\n';
    transmitLength = size_t(length);
    lastMode = f.mode;
  }
  transmitOffset = 0;
}
