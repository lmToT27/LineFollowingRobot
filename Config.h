#pragma once
#include <Arduino.h>

// Line sensor pins ordered from the robot's left to its right.
constexpr int SENSOR_PINS[] = {PA7, PA6, PA5, PA4, PA3, PA2, PA1, PA0};
constexpr int SENSOR_COUNT = sizeof(SENSOR_PINS) / sizeof(SENSOR_PINS[0]);

// Perfboard pin map: SW2 is reserved; PA11/PA12 remain free for USB.
constexpr int DIP_PINS[] = {PA10, PB8, PB0, PB9};
constexpr int LINE_SWITCH_PIN = DIP_PINS[0];   // SW1: start line calibration.
constexpr int MOTOR_SWITCH_PIN = DIP_PINS[3];  // SW4: enable/disable motors.
constexpr int DIAGNOSTIC_SWITCH_PIN = DIP_PINS[2];  // SW3: offline diagnosis.

// Motor driver pins (TB6612FNG-style bridge) and polarity.
constexpr int STANDBY_PIN = PB10;
constexpr int LEFT_MOTOR_PWM_PIN = PA8;
constexpr int LEFT_MOTOR_IN1_PIN = PB12;
constexpr int LEFT_MOTOR_IN2_PIN = PB15;
constexpr int RIGHT_MOTOR_PWM_PIN = PA9;
constexpr int RIGHT_MOTOR_IN1_PIN = PB14;
constexpr int RIGHT_MOTOR_IN2_PIN = PB13;
constexpr bool INVERT_LEFT_MOTOR = false;
constexpr bool INVERT_RIGHT_MOTOR = false;
constexpr uint32_t MOTOR_PWM_FREQ_HZ = 20000;

constexpr bool INVERT_STEERING = false;
constexpr bool BLACK_IS_HIGH_ADC = true;

// Measured chassis geometry. Positive sensor lookahead is ahead of the axle.
constexpr float WHEEL_TRACK_MM = 126.0f;
constexpr float WHEEL_DIAMETER_MM = 45.0f;
constexpr float SENSOR_LOOKAHEAD_MM = 154.0f;
constexpr float LINE_WIDTH_MM = 18.0f;
// User measured approximately 8 mm on the installed array (not the standard
// Pololu 9.525 mm pitch). Refine this measurement if necessary.
constexpr float SENSOR_PITCH_MM = 8.0f;
constexpr float SENSOR_POSITION_STEP = 0.2f;
constexpr float SENSOR_MM_PER_POSITION = SENSOR_PITCH_MM / SENSOR_POSITION_STEP;

// User floor test: approximately 103 cm in 2 s at equal PWM 65, repeated twice.
// This is an average from rest, including ramp/stop effects, NOT encoder feedback
// or an identified steady-speed curve. Small drift varied left/right; no trim.
constexpr int SPEED_CALIBRATION_PWM = 65;
constexpr float SPEED_CALIBRATION_DISTANCE_MM = 1030.0f;
constexpr uint32_t SPEED_CALIBRATION_DURATION_MS = 2000;
#ifndef ROBOT_CALIBRATED_SPEED_MM_S
#define ROBOT_CALIBRATED_SPEED_MM_S (SPEED_CALIBRATION_DISTANCE_MM * 1000.0f / SPEED_CALIBRATION_DURATION_MS)
#endif
constexpr float SPEED_AT_CALIBRATION_MM_S = ROBOT_CALIBRATED_SPEED_MM_S;
constexpr float MOTOR_RATED_RPM = 1000.0f;
constexpr float MOTOR_RATED_VOLTAGE = 6.0f;
constexpr float BATTERY_NOMINAL_VOLTAGE = 7.4f;
constexpr float ESTIMATED_LOADED_SPEED_FACTOR = 0.65f;
// Optional USB-only observe boot. The normal boot follows with SW3 OFF;
// SW3 ON selects offline tests. SW4 still gates all motor commands.
constexpr bool DIAGNOSTIC_BOOT_OBSERVE = false;
constexpr uint32_t DIAGNOSTIC_PERIOD_MS = 40;
constexpr int DIAGNOSTIC_PULSE_MAX_PWM = 110;
constexpr uint32_t DIAGNOSTIC_PULSE_MAX_MS = 3000;
constexpr int OFFLINE_TEST_PWM = SPEED_CALIBRATION_PWM;
constexpr uint32_t OFFLINE_TEST_MS = SPEED_CALIBRATION_DURATION_MS;
constexpr int OFFLINE_PREVIEW_MAX_PWM = 85;

// Control loop & calibration.
constexpr uint32_t CONTROL_PERIOD_US = 2000;
constexpr uint32_t CALIBRATION_MS = 3000;
constexpr int MIN_SENSOR_SPAN = 200;
constexpr float CLUSTER_FLOOR = 0.45f;
constexpr float LINE_PEAK = 0.55f;

// Limit average drive voltage for 6 V motors on a fully charged 2S pack (8.4 V).
constexpr int MAX_PWM = 255L * 6000 / 8400;
// Full straight-line PWM and base PWM for a tight curve.
constexpr int STRAIGHT_PWM = 120;
constexpr int CORNER_PWM = 70;
// PWM change per nominal control period; braking is faster than acceleration.
constexpr int PWM_ACCEL_STEP = 8;
constexpr int PWM_BRAKE_STEP = 24;

// Adaptive PID steering parameters.
constexpr float STEERING_DEADBAND_MM = 1.2f;
constexpr float STEERING_DEADBAND = STEERING_DEADBAND_MM / SENSOR_MM_PER_POSITION;
constexpr float CURVE_START_MM = LINE_WIDTH_MM * 0.2f;
constexpr float CURVE_FULL_MM = SENSOR_PITCH_MM * (SENSOR_COUNT - 1) * 0.5f - LINE_WIDTH_MM * 0.5f;
// Direct position gains: PWM/mm and PWM*s/mm. I is disabled for the baseline;
// the measured drift was not consistently on one side.
constexpr float LINE_KP_CENTER = 3.0f;
constexpr float LINE_KP_EDGE = 3.5f;
constexpr float LINE_KD_CENTER = 0.08f;
constexpr float LINE_KD_EDGE = 0.10f;
constexpr float LINE_KI = 0.0f;
constexpr float INTEGRAL_MAX_PWM = 5.0f;
constexpr float STEERING_SIGN_GUARD_MM = LINE_WIDTH_MM * 0.5f;
// Filter time constants keep adaptation consistent when a loop runs late.
constexpr float ERROR_FILTER_TAU_US = 2000.0f;
constexpr float RATE_FILTER_TAU_US = 3700.0f;
constexpr float CURVE_BRAKE_TAU_US = 1600.0f;
constexpr float CURVE_RECOVER_TAU_US = 100000.0f;
constexpr float CURVE_PREVIEW_SECONDS = 0.025f;
constexpr float FAST_SPEED_TAPER_MM = LINE_WIDTH_MM * 0.4f;
constexpr float CURVE_FULL_RATE_MM_S = 700.0f;
constexpr float REVERSE_ASSIST_START_MM = 18.4f;
constexpr float REVERSE_ASSIST_FULL_MM = SENSOR_PITCH_MM * (SENSOR_COUNT - 1) * 0.5f;
constexpr int MAX_REVERSE_STEER_PWM = 75;

// Line observation and bounded recovery parameters.
constexpr float CENTER_ERROR_LIMIT_MM = (LINE_WIDTH_MM + SENSOR_PITCH_MM) * 0.5f;
// Used only to confirm a narrow stripe when rearming a stopped robot.
// Width alone is deliberately NOT used to classify a corner while driving.
constexpr int MAX_NARROW_LINE_SENSORS = int(LINE_WIDTH_MM / SENSOR_PITCH_MM) + 1;
// A one-sided wide mark or separate branch is an early braking/direction cue,
// not permission for a blind advance or an unconditional turn.
constexpr int EDGE_PREVIEW_CONFIRM_SAMPLES = 2;
// The reported sensor overrun was about 70 mm (~136 ms at measured PWM 65),
// already at the old 150 ms limit. Retain a confirmed side through roughly
// one 154 mm lookahead traversal (~300 ms), with a small margin.
constexpr uint32_t EDGE_PREVIEW_MEMORY_US = 350000;
constexpr uint32_t EDGE_PREVIEW_BRAKE_MEMORY_US = 150000;
constexpr uint32_t EDGE_PREVIEW_CLEAR_STRAIGHT_US = 30000;
constexpr uint32_t SHARP_RECOVERY_TIMEOUT_US = 600000;
// Use the floor-tested PWM rather than an unmeasured low-voltage pivot level.
constexpr int RECOVERY_PIVOT_PWM = 65;
// Generic tie-break only when sensor observations cannot distinguish two exits.
// No map, junction index, or prerecorded sequence is used.
constexpr int JUNCTION_TIE_BREAK_DIR = 1;  // +1 = right, -1 = left.
constexpr int LINE_LOSS_CONFIRM_SAMPLES = 3;
constexpr uint32_t LINE_LOSS_HOLD_US = 20000;
constexpr uint32_t LINE_LOSS_UNKNOWN_WAIT_US = 80000;
constexpr uint32_t LINE_RECOVERY_FIRST_SWEEP_US = 400000;
constexpr uint32_t LINE_RECOVERY_TIMEOUT_US = 900000;
constexpr uint32_t LINE_REACQUIRE_CONFIRM_US = 12000;
constexpr int LINE_REACQUIRE_SAMPLES = 3;
constexpr uint32_t LINE_RECOVERY_SETTLE_US = 200000;
constexpr uint32_t STOPPED_LINE_RESUME_US = 250000;
constexpr uint32_t LINE_SIDE_MEMORY_US = 150000;

static_assert(SENSOR_LOOKAHEAD_MM > LINE_WIDTH_MM && WHEEL_TRACK_MM > 0.0f,
              "Invalid chassis geometry");
static_assert(SENSOR_PITCH_MM > 0.0f && SPEED_CALIBRATION_PWM > 0,
              "Invalid sensor or speed calibration");
static_assert(SPEED_CALIBRATION_DURATION_MS > 0 && SPEED_CALIBRATION_DISTANCE_MM > 0.0f,
              "Invalid floor-test measurement");
static_assert(CURVE_FULL_MM > CURVE_START_MM && FAST_SPEED_TAPER_MM > STEERING_DEADBAND_MM &&
              MAX_NARROW_LINE_SENSORS < SENSOR_COUNT,
              "Line width is incompatible with the sensor array");
static_assert(REVERSE_ASSIST_FULL_MM > REVERSE_ASSIST_START_MM && LINE_KP_CENTER > 0,
              "Invalid steering parameters");
static_assert(EDGE_PREVIEW_CONFIRM_SAMPLES > 0 &&
              EDGE_PREVIEW_BRAKE_MEMORY_US <= EDGE_PREVIEW_MEMORY_US &&
              SHARP_RECOVERY_TIMEOUT_US <= LINE_RECOVERY_TIMEOUT_US,
              "Invalid preview/recovery timing");

// Status LEDs & ToF obstacle avoidance (always enabled).
constexpr int CALIBRATION_LED_PIN = PC13;  // Black Pill user LED, active low.
constexpr int TOF_SCL_PIN = PB6;
constexpr int TOF_SDA_PIN = PB7;
constexpr int TOF_STATUS_PIN = PB5;        // High while the VL53L1X delivers fresh frames.
constexpr int SENSOR_SETBACK_MM = 34;
constexpr int OBSTACLE_STOP_MM = 100;
constexpr int OBSTACLE_BRAKE_MARGIN_MM = 15;
constexpr int OBSTACLE_RESUME_MM = 130;
constexpr int OBSTACLE_CLEAR_FRAMES = 4;
