#include <assert.h>
#include <stdio.h>
#include "../Follower.cpp"
#include "../Drive.cpp"
#include "../LineSensors.cpp"
#include "../Diagnostics.cpp"

int testPwm[32] = {}, testAdc[32] = {};
uint32_t testMillis;
TestSerial Serial;

void fillAdc(int raw) {
  for (int pin : SENSOR_PINS) testAdc[pin] = raw;
}

void send(const char *text, uint32_t now, bool motorAllowed) {
  Serial.input += text;
  Serial.input += '\n';
  for (int i = 0; i < 20; ++i) pollDiagnostics(now, motorAllowed, false, false);
}

int main() {
  // Sensor channels must remain observable before calibration, and reset their
  // old scale on a new calibration instead of publishing stale normalized data.
  fillAdc(100);
  readLine();
  assert(lineSensorDiagnostic(0).raw == 100);
  assert(!lineCalibrationValid());
  startLineCalibration();
  assert(!stepLineCalibration());
  fillAdc(3000);
  testMillis = 1000;
  assert(!stepLineCalibration());
  testMillis = CALIBRATION_MS;
  assert(stepLineCalibration());
  assert(lineCalibrationValid());
  fillAdc(100);
  LineReading line = readLine();
  assert(line.peak == 0 && line.clusterCount == 0);
  testAdc[SENSOR_PINS[3]] = testAdc[SENSOR_PINS[4]] = 3000;
  line = readLine();
  assert(fabsf(line.position) < 1e-6f && line.clusterCount == 1);
  fillAdc(100);
  testAdc[SENSOR_PINS[0]] = testAdc[SENSOR_PINS[1]] = 3000;
  line = readLine();
  assert(line.position < 0 && line.outerLeft && !line.outerRight);
  WheelCommand preview = previewFollower(line, 2000, true);
  assert(preview.left < preview.right);
  fillAdc(3000);
  line = readLine();
  assert(line.outerLeft && line.outerRight);
  const LineSensorDiagnostic sensor = lineSensorDiagnostic(0);
  assert(sensor.minimum == 100 && sensor.maximum == 3000 && sensor.strength == 1.0f);

  // Offline SW3 bench works without USB. A speed pulse requires an OFF->ON
  // motor-switch cycle after selecting the mode and never repeats on its own.
  Serial.connected = false;
  pollDiagnostics(0, false, true, true);
  assert(diagnosticMode() == DiagnosticMode::Bench);
  pollDiagnostics(2, true, true, true);
  assert(diagnosticMode() == DiagnosticMode::Bench);
  pollDiagnostics(4, true, true, false);
  assert(diagnosticMode() == DiagnosticMode::Observe);
  pollDiagnostics(6, false, true, false);
  pollDiagnostics(26, false, true, false);
  pollDiagnostics(28, true, true, false);
  assert(diagnosticMode() == DiagnosticMode::Pulse);
  assert(diagnosticPulseTarget().left == OFFLINE_TEST_PWM);
  pollDiagnostics(28 + OFFLINE_TEST_MS - 1, true, true, false);
  assert(diagnosticMode() == DiagnosticMode::Pulse);
  pollDiagnostics(28 + OFFLINE_TEST_MS, true, true, false);
  assert(diagnosticMode() == DiagnosticMode::Observe);
  pollDiagnostics(40 + OFFLINE_TEST_MS, true, true, false);
  assert(diagnosticMode() == DiagnosticMode::Observe);
  pollDiagnostics(42 + OFFLINE_TEST_MS, false, true, false);
  pollDiagnostics(62 + OFFLINE_TEST_MS, false, true, false);
  pollDiagnostics(64 + OFFLINE_TEST_MS, true, true, false);
  assert(diagnosticMode() == DiagnosticMode::Pulse);
  cancelDiagnosticPulse();
  assert(diagnosticMode() == DiagnosticMode::Observe);
  pollDiagnostics(66 + OFFLINE_TEST_MS, false, false, false);
  assert(diagnosticMode() == DiagnosticMode::Follow);

  // USB pulse commands reject bad input, require SW4, and stop even if the host
  // is not reading telemetry. No serial write exceeds one 32-byte chunk.
  beginDiagnostics();
  Serial.connected = true;
  send("pulse 40 40 200", 3000, false);
  assert(diagnosticMode() != DiagnosticMode::Pulse);
  send("pulse 40 -40 200", 3000, true);
  assert(diagnosticMode() == DiagnosticMode::Pulse);
  Serial.room = 0;
  send("stop", 3002, true);
  assert(diagnosticMode() == DiagnosticMode::Observe);
  Serial.room = 128;
  for (const char *bad : {"pulse 999 0 200", "pulse 40 40 9999999999999999999999999",
                          "pulse 10+20 100", "pulse 40 40 -1", "pulse 40 40 200 garbage"}) {
    send(bad, 3004, true);
    assert(diagnosticMode() == DiagnosticMode::Observe);
  }
  send("mark left", 3004, true);
  for (uint32_t now = 4000; now < 4200; now += 2) {
    pollDiagnostics(now, false, false, false);
    publishDiagnostics(now, CONTROL_PERIOD_US, 2, false, false, line, {0, 0});
  }
  assert(Serial.biggestWrite <= 32);
  assert(Serial.output.find("ms,dt_us,op,mode,fault,mark") != std::string::npos);
  assert(Serial.output.find(",left,") != std::string::npos);
  // Every completed CSV data row has the same number of columns as the header.
  size_t cursor = 0;
  int columns = -1, rows = 0;
  while (cursor < Serial.output.size()) {
    const size_t end = Serial.output.find('\n', cursor);
    if (end == std::string::npos) break;
    const std::string row = Serial.output.substr(cursor, end - cursor);
    cursor = end + 1;
    if (row.empty() || row[0] == '#') continue;
    const int count = int(std::count(row.begin(), row.end(), ','));
    if (columns < 0) columns = count;
    else { assert(count == columns); ++rows; }
  }
  assert(rows > 0);
  startLineCalibration();
  assert(!lineCalibrationValid());
  readLine();
  assert(lineSensorDiagnostic(0).strength == 0.0f);
  puts("Sensor and offline/USB diagnostics tests passed.");
}
