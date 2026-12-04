#include <Arduino.h>

// Black Pill STM32F411CE pin map from the main branch wiring guide.
// Logic supply: 3.3 V. Share GND between all modules.

// QTR-8A analog outputs, from the robot's leftmost eye to the rightmost eye.
constexpr int QTR_PINS[] = {PA7, PA6, PA5, PA4, PA3, PA2, PA1, PA0};

// DIP switches SW1 through SW4. Each switch closes to GND when ON.
constexpr int SW1_PIN = PA10;
constexpr int SW2_PIN = PB8;
constexpr int SW3_PIN = PB0;
constexpr int SW4_PIN = PB9;

// TB6612FNG. Channel A drives the left motor; channel B drives the right motor.
constexpr int TB6612_PWMA_PIN = PA8;
constexpr int TB6612_AIN1_PIN = PB12;
constexpr int TB6612_AIN2_PIN = PB15;
constexpr int TB6612_PWMB_PIN = PA9;
constexpr int TB6612_BIN1_PIN = PB14;
constexpr int TB6612_BIN2_PIN = PB13;
constexpr int TB6612_STBY_PIN = PB10;

// VL53L1X software I2C. GPIO1 on the breakout is left disconnected.
constexpr int TOF_SCL_PIN = PB6;
constexpr int TOF_SDA_PIN = PB7;

// PC13 is the onboard active-low LED; PB5 drives the external ToF status LED.
constexpr int ONBOARD_LED_PIN = PC13;
constexpr int TOF_STATUS_LED_PIN = PB5;

// Reserved by USB: PA11 (D-) and PA12 (D+).

void setup() {}
void loop() {}
