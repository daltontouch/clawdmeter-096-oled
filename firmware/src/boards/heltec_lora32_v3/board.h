#pragma once

// Heltec WiFi LoRa 32 (V3) — ESP32-S3FN8 (8 MB flash, no PSRAM) with a
// built-in 0.96" 128x64 monochrome SSD1306 OLED on I2C. No touch, no PMU,
// no IMU, no speaker. USB goes through a CP2102 bridge (UART0), not the S3's
// native USB, so Serial is the hardware UART — no ARDUINO_USB_CDC_ON_BOOT.
//
// Pins match the Arduino variant (variants/heltec_wifi_lora_32_V3/
// pins_arduino.h) and Heltec's SSD1306 demo. The variant already declares
// `Vext`, `LED`, `SDA_OLED`, ... as `static const` — so these use distinct
// names; a `#define LED` here would collide with the variant.
//
// The LoRa SX1262 (SPI on 8-14) is left untouched.

#define BOARD_NAME           "Heltec LoRa32 V3"

// ---- Display geometry ----
#define LCD_WIDTH            128
#define LCD_HEIGHT           64

// ---- OLED (SSD1306 over I2C) ----
#define OLED_SDA             17
#define OLED_SCL             18
#define OLED_RST             21     // active LOW; ThingPulse driver doesn't pulse it
#define OLED_ADDR            0x3C
#define OLED_I2C_HZ          500000 // same as Heltec's demo

// Vext rail powers the OLED (and the external header). Active LOW: drive it
// LOW before talking to the panel or the display stays dark.
#define VEXT_CTRL            36

// White status LED — forced off at boot.
#define STATUS_LED           35

// ---- Buttons ----
// PRG (GPIO 0, active LOW) is the only onboard user button — RST is a
// hardware reset. It takes the PWR role (power.cpp): short press toggles
// splash <-> usage, hold ~3 s and release to re-pair.
#define BTN_PRG_GPIO         0
// Optional external push button, GPIO 7 -> GND (internal pull-up, active
// LOW). PRIMARY role (input.cpp): hold to send HID Space (voice-mode PTT).
// GPIO 7 is free on V3/V3.2 and not a strapping pin.
#define BTN_PTT_GPIO         7

// ---- Capability flags ----
#define BOARD_HAS_SECONDARY_BUTTON 0
#define BOARD_HAS_ROTATION         0
#define BOARD_HAS_IMU              0
// The V3 has a battery divider on GPIO 1 gated by ADC_Ctrl (GPIO 37), but
// the gate's polarity differs between V3 and V3.2 boards. Left off until it
// can be verified on hardware.
#define BOARD_HAS_BATTERY          0
#define BOARD_HAS_IO_EXPANDER      0
#define BOARD_HAS_SOUND            0
