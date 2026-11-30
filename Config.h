#pragma once
#include <Arduino.h>

// Sensor pins are ordered from the robot's left to its right.
constexpr int SENSOR_PINS[] = {PA7, PA6, PA5, PA4, PA3, PA2, PA1, PA0};
constexpr int SENSOR_COUNT = sizeof(SENSOR_PINS) / sizeof(SENSOR_PINS[0]);
constexpr int DIP_PINS[] = {PA10, PA11, PB8, PB9};  // SW1 through SW4.
constexpr int STANDBY_PIN = PB10;
constexpr bool INVERT_STEERING = false;
constexpr bool BLACK_IS_HIGH_ADC = true;

constexpr uint32_t CONTROL_PERIOD_US = 2000;
constexpr uint32_t CALIBRATION_MS = 3000;
constexpr int MIN_SENSOR_SPAN = 200;
constexpr float CLUSTER_FLOOR = 0.45f;
constexpr float LINE_PEAK = 0.55f;

constexpr int STRAIGHT_PWM = 120;
constexpr int CORNER_PWM = 80;
constexpr int PWM_STEP = 8;
constexpr uint32_t STRAIGHT_CONFIRM_US = 80000;
constexpr int CORNER_PIVOT_PWM = 45;
constexpr uint32_t TURN_PROBE_US = 180000;
constexpr uint32_t CORNER_TIMEOUT_US = 2400000;
// Limit average drive voltage for 6 V motors and a fully charged 2S pack.
constexpr int MAX_PWM = 255L * 6000 / 8400;
constexpr float STEERING_GAIN = 40.0f;
constexpr float STEERING_D_GAIN = 35.0f;
constexpr float ASSIST_START = 0.20f;
constexpr float ASSIST_FULL = 0.60f;
constexpr float STEERING_DEADBAND = 0.03f;
constexpr float TURN_DIRECTION_MIN_ERROR = 0.10f;
constexpr float CENTER_ERROR_LIMIT = 0.24f;
constexpr int CORNER_CENTER_SAMPLES = 3;
constexpr int CORNER_CONFIRM_SAMPLES = 3;

constexpr int CALIBRATION_LED_PIN = PC13;  // Black Pill user LED, active low.
constexpr int TOF_STATUS_PIN = PB7;  // High while the VL53L1X delivers fresh frames.
constexpr int OBSTACLE_STOP_MM = 100;
constexpr int OBSTACLE_BRAKE_MARGIN_MM = 15;
constexpr int OBSTACLE_RESUME_MM = 130;
constexpr int OBSTACLE_CLEAR_FRAMES = 3;

// Compatibility for an old DistanceHold.cpp tab retained by the Arduino IDE.
constexpr int SENSOR_SETBACK_MM = 34;
constexpr int MAX_TARGET_MM = 600;
constexpr int TARGET_MM = 100;
constexpr int HOLD_BAND_MM = 10;
constexpr int DISTANCE_MAX_PWM = 60;
constexpr int DISTANCE_MIN_PWM = 40;
