#include "../../hal/touch_hal.h"
#include "board.h"
#include <Arduino.h>
#include <Wire.h>

// Minimal FT3168 reader (FocalTech standard register layout). Shared
// verbatim with the AMOLED-1.8 / 2.06 ports — same chip, different pins.
//   reg 0x02:        low nibble = active finger count
//   reg 0x03 / 0x04: X1 high (low nibble) + X1 low
//   reg 0x05 / 0x06: Y1 high (low nibble) + Y1 low
// Axes match the panel's native portrait orientation (Waveshare's Arduino
// demo feeds them to LVGL unswapped), so no swap/mirror is applied.

static volatile bool     touch_data_ready = false;
static volatile bool     touch_pressed = false;
static volatile uint16_t touch_x = 0;
static volatile uint16_t touch_y = 0;

static void IRAM_ATTR touch_isr(void) {
    touch_data_ready = true;
}

static void ft3168_read_into_shared_state(void) {
    Wire.beginTransmission(FT3168_ADDR);
    Wire.write(0x02);
    if (Wire.endTransmission(false) != 0) { touch_pressed = false; return; }
    if (Wire.requestFrom(FT3168_ADDR, (uint8_t)5) != 5) { touch_pressed = false; return; }
    uint8_t fingers = Wire.read() & 0x0F;
    uint8_t xH = Wire.read();
    uint8_t xL = Wire.read();
    uint8_t yH = Wire.read();
    uint8_t yL = Wire.read();
    if (fingers == 0 || fingers > 5) {
        touch_pressed = false;
        return;
    }
    uint16_t x = ((uint16_t)(xH & 0x0F) << 8) | xL;
    uint16_t y = ((uint16_t)(yH & 0x0F) << 8) | yL;
    // Vendor demo clamps too — the controller can report one past the edge.
    touch_x = x < LCD_WIDTH  ? x : LCD_WIDTH  - 1;
    touch_y = y < LCD_HEIGHT ? y : LCD_HEIGHT - 1;
    touch_pressed = true;
}

void touch_hal_init(void) {
    // Reset was already pulsed in board_init() (shared with LCD_RESET).
    // Device-mode register 0x00 = 0x00: normal operating mode (what the
    // vendor demo writes), then power-mode 0xA5 = 0x00: active scanning.
    Wire.beginTransmission(FT3168_ADDR);
    Wire.write(0x00);
    Wire.write(0x00);
    Wire.endTransmission();
    Wire.beginTransmission(FT3168_ADDR);
    Wire.write(0xA5);
    Wire.write(0x00);
    Wire.endTransmission();

    // Log device ID for diagnostics (0xA0). Don't fail if it reads weird —
    // Waveshare's FT3168 variants sometimes report unexpected IDs.
    Wire.beginTransmission(FT3168_ADDR);
    Wire.write(0xA0);
    if (Wire.endTransmission(false) == 0 && Wire.requestFrom(FT3168_ADDR, (uint8_t)1) == 1) {
        Serial.printf("FT3168 ID=0x%02X\n", Wire.read());
    } else {
        Serial.println("FT3168 ID read failed");
    }

    pinMode(TP_INT, INPUT_PULLUP);
    attachInterrupt(TP_INT, touch_isr, FALLING);
    Serial.println("FT3168 attached on INT pin");
}

void touch_hal_read(uint16_t* x, uint16_t* y, bool* pressed) {
    if (touch_data_ready) {
        touch_data_ready = false;
        ft3168_read_into_shared_state();
    }
    *x = touch_x;
    *y = touch_y;
    *pressed = touch_pressed;
}
