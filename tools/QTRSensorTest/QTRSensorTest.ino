#include <Arduino.h>
#include "../../Config.h"
#include "../../Follower.h"
#include "../../LineSensors.h"
#include "../../RunTrace.h"

#if !defined(USBCON) || !defined(USBD_USE_CDC)
#error "Select USB support: CDC (generic Serial supersede U(S)ART)."
#endif

enum class TestMode : uint8_t { Off, Calibrating, Ready, Failed };
TestMode testMode = TestMode::Off;

void setup() {
  // Keep an attached TB6612FNG in standby. Only the sensor inputs are sampled.
  digitalWrite(STANDBY_PIN, LOW);
  pinMode(STANDBY_PIN, OUTPUT);
  analogReadResolution(12);
  for (int pin : SENSOR_PINS) pinMode(pin, INPUT_ANALOG);
  beginRunTrace();
}

void loop() {
  // Serial command 'c' starts the same calibration used by the robot.
  pollRunTrace();
  if (takeTraceCalibrationRequest()) {
    startLineCalibration();
    resetFollowerPreview();
    testMode = TestMode::Calibrating;
  }

  static uint32_t lastSampleUs = micros();
  const uint32_t now = micros();
  const uint32_t elapsed = now - lastSampleUs;
  if (elapsed < CONTROL_PERIOD_US) return;
  lastSampleUs = now;

  if (testMode == TestMode::Calibrating && stepLineCalibration()) {
    testMode = lineCalibrationValid() ? TestMode::Ready : TestMode::Failed;
  }

  LineReading line{};
  FollowerPreview preview{};
  if (testMode == TestMode::Ready) {
    line = readLine();
    preview = previewFollower(line, now);
  }
  // Preview runs the production PID with its own history and computes PWM.
  publishLiveTrace(now, elapsed, uint8_t(testMode), true, false,
                   line, preview.target, {0, 0}, preview.control);
}
