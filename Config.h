#pragma once
#include <Arduino.h>

// Line sensor pins ordered from the robot's left to its right.
constexpr int SENSOR_PINS[] = {PA7, PA6, PA5, PA4, PA3, PA2, PA1, PA0};
constexpr int SENSOR_COUNT = sizeof(SENSOR_PINS) / sizeof(SENSOR_PINS[0]);

// DIP switches SW1..SW4. SW2 (index 1) is reserved/untouched (PA11 is USB DM).
constexpr int DIP_PINS[] = {PA10, PA11, PB8, PB9};
constexpr int LINE_SWITCH_PIN = DIP_PINS[0];   // SW1: start line calibration.
constexpr int MOTOR_SWITCH_PIN = DIP_PINS[3];  // SW4: enable/disable motors.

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

// Control loop & calibration.
constexpr uint32_t CONTROL_PERIOD_US = 2000;
constexpr uint32_t CALIBRATION_MS = 3000;
constexpr int MIN_SENSOR_SPAN = 200;
constexpr float CLUSTER_FLOOR = 0.45f;
constexpr float LINE_PEAK = 0.55f;

// Battery positive feeds TB6612FNG VM directly. The LM2596 supplies the 3.3 V electronics.
// Set the duty ceiling for 6 V motors using the 8.4 V full-charge design value.
constexpr int MAX_PWM = 255L * 6000 / 8400;
constexpr int STRAIGHT_PWM = 145;
constexpr int CORNER_PWM = 85;
constexpr int PWM_STEP = 12;

// Adaptive PID steering parameters.
constexpr float STEERING_DEADBAND = 0.025f;
constexpr float CURVE_START_ERROR = 0.08f;
constexpr float CURVE_FULL_ERROR = 0.55f;
constexpr float KP_MIN = 45.0f;
constexpr float KP_MAX = 175.0f;
constexpr float KI_GAIN = 40.0f;
constexpr float INTEGRAL_MAX_PWM = 22.0f;
constexpr float KD_MIN = 20.0f;
constexpr float KD_MAX = 50.0f;
constexpr float REVERSE_ASSIST_START = 0.46f;
constexpr float REVERSE_ASSIST_FULL = 0.70f;
constexpr int MAX_REVERSE_STEER_PWM = 75;

// Corner, fork, and line-loss adaptation parameters.
constexpr float CENTER_ERROR_LIMIT = 0.28f;
constexpr float EDGE_LOSS_ERROR_MIN = 0.30f;
constexpr int CORNER_WIDTH_MIN = 4;
constexpr int CORNER_CONFIRM_SAMPLES = 3;
constexpr int CORNER_CENTER_SAMPLES = 2;
constexpr int CORNER_PIVOT_PWM = 65;
constexpr int CORNER_PIVOT_CATCH_PWM = 48;
constexpr int PREFERRED_BRANCH_SIDE = 1;  // Physical side: +1 right, -1 left.
constexpr uint32_t TURN_ADVANCE_LIMIT_US = 100000;
constexpr uint32_t LINE_LOSS_COAST_US = 40000;
constexpr uint32_t BOTH_EDGES_MEMORY_US = 140000;
constexpr uint32_t CORNER_TIMEOUT_US = 1500000;

// Status LEDs & ToF obstacle avoidance (always enabled).
constexpr int CALIBRATION_LED_PIN = PC13;  // Black Pill user LED, active low.
constexpr int TOF_STATUS_PIN = PB7;        // High while the VL53L1X delivers fresh frames.
constexpr int SENSOR_SETBACK_MM = 34;
constexpr int OBSTACLE_STOP_MM = 100;
constexpr int OBSTACLE_BRAKE_MARGIN_MM = 15;
constexpr int OBSTACLE_RESUME_MM = 130;
constexpr int OBSTACLE_CLEAR_FRAMES = 4;
