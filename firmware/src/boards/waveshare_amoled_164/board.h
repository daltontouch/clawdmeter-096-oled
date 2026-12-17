#pragma once

// Waveshare ESP32-S3-Touch-AMOLED-1.64 (v2 / schematic Rev1.1) — narrow
// portrait AMOLED kit. 280x456 CO5300 (QSPI) + FT3168 touch + QMI8658 IMU
// + ETA6098 charger. No PMU, no IO expander, no audio codec.
// Module is ESP32-S3R8 (8 MB OPI PSRAM) with a 16 MB W25Q128 flash.
//
// Pin map from Waveshare's demo sources (lcd_config.h / i2c_bsp.c) and the
// schematic's GPIO table. The vendor demo drives the panel through an
// "SH8601" esp_lcd driver, but its init sequence (0xC4 0x80 SPI mode,
// 0x63 0xFF HBM brightness) is the CO5300's — identical to Arduino_CO5300.

#define BOARD_NAME           "Waveshare AMOLED 1.64"

// ---- Display geometry ----
#define LCD_WIDTH            280
#define LCD_HEIGHT           456
// The 280-wide viewport starts at controller column 20 (the vendor flush
// callback adds 0x14 to every x coordinate).
#define LCD_COL_OFFSET       20

// ---- QSPI display pins (CO5300) ----
#define LCD_CS               46
#define LCD_SCLK             10
#define LCD_SDIO0            11
#define LCD_SDIO1            12
#define LCD_SDIO2            13
#define LCD_SDIO3            14
// Direct GPIO. The schematic straps TP_RESET to the same net (R35 0R,
// R34 NC), so one pulse in board_init() resets both panel and touch.
#define LCD_RESET            21

// ---- I2C bus (FT3168 + QMI8658 share this bus) ----
#define IIC_SDA              47
#define IIC_SCL              48

// ---- Touch (FT3168 via the same inline FocalTech reader as the 1.8/2.06) ----
#define TP_INT               18
#define FT3168_ADDR          0x38

// ---- Battery ----
// VBAT -> 200k/100k divider -> BAT_ADC (GPIO 4, ADC1_CH3), so ×3. The
// ETA6098 charger's STAT pin only drives an LED — charging and VBUS state
// are not readable.
#define BAT_ADC_PIN          4
#define BAT_VOLT_DIVIDER     3.0f

// ---- Buttons ----
// BOOT (GPIO 0, active LOW) is the only onboard user button — the other key
// is RESET (EN). It plays the PWR role (power.cpp): short press cycles
// animations (splash) / brightness (usage), hold ~3 s then release re-pairs.
// Tap the panel to toggle splash <-> usage.
#define BTN_BOOT_GPIO        0
// Optional external push button, GPIO 1 -> GND (internal pull-up, active
// LOW), on header P1 pin 1. PRIMARY role: hold to send HID Space (PTT).
// Unwired, the pull-up keeps it HIGH and it never reports held.
#define BTN_PTT_GPIO         1

// ---- Capability flags ----
#define BOARD_HAS_SECONDARY_BUTTON 0
#define BOARD_HAS_ROTATION         0
#define BOARD_HAS_IMU              0    // QMI8658 present but unused
#define BOARD_HAS_BATTERY          1
#define BOARD_HAS_IO_EXPANDER      0
