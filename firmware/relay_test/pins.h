// pins.h — Smart Thermostat Rev 1 mainboard
#pragma once

// Relays (via ULN2003, active HIGH)
#define PIN_RLY_WOB    33   // RLY1 -> W/OB (heat or heat-pump reversing valve)
#define PIN_RLY_Y      25   // RLY2 -> Y    (compressor / cooling)
#define PIN_RLY_G      26   // RLY3 -> G    (fan)
#define PIN_RLY_SPARE  27   // RLY4 -> SPARE (AUX/W2 or accessory)

// Rotary encoder (external pull-ups, active LOW)
#define PIN_ENC_A      34   // input-only pin, no internal pull-up
#define PIN_ENC_B      35   // input-only pin, no internal pull-up
#define PIN_ENC_SW     32

// Display (SPI, VSPI pins)
#define PIN_TFT_SCK    18
#define PIN_TFT_MISO   19
#define PIN_TFT_MOSI   23
#define PIN_TFT_CS     17
#define PIN_TFT_DC     16
#define PIN_TFT_RST     4
#define PIN_TFT_BL      5

// Sensor (I2C)
#define PIN_I2C_SDA    21
#define PIN_I2C_SCL    22
