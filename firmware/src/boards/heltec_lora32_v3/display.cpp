#include "../../hal/display_hal.h"
#include "board.h"
#include "oled.h"
#include <Arduino.h>

// SSD1306 128x64 mono OLED via the ThingPulse driver (the library Heltec's
// HT_SSD1306Wire is forked from — same API as Heltec's text demo). Drawing is
// done by oled_ui.cpp; LVGL still runs in main.cpp but its flush lands here
// and is dropped.

static SSD1306Wire oled(OLED_ADDR, OLED_SDA, OLED_SCL, GEOMETRY_128_64,
                        I2C_ONE, OLED_I2C_HZ);
static int16_t last_level = -1;

SSD1306Wire& oled_display(void) { return oled; }

void display_hal_init(void) {
    // Construction is static; nothing else to set up before begin().
}

void display_hal_begin(void) {
    oled.init();
    oled.flipScreenVertically();
    oled.clear();
    oled.display();
}

// Idle fade drives this with 0..255. Level 0 turns the panel off outright
// (an SSD1306 at contrast 0 still glows, and static OLED content burns in);
// anything else maps onto the driver's contrast + precharge brightness.
void display_hal_set_brightness(uint8_t level) {
    if (level == last_level) return;
    if (level == 0) {
        oled.displayOff();
    } else {
        if (last_level <= 0) oled.displayOn();
        oled.setBrightness(level);
    }
    last_level = level;
}

void display_hal_fill_screen(uint16_t color) {
    oled.setColor(color ? WHITE : BLACK);
    oled.fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT);
    oled.display();
    oled.setColor(WHITE);
}

void display_hal_draw_bitmap(int32_t x, int32_t y, int32_t w, int32_t h,
                             const uint16_t* pixels) {
    // LVGL renders an empty screen on this board; oled_ui.cpp owns the panel.
    (void)x; (void)y; (void)w; (void)h; (void)pixels;
}

void display_hal_tick(void) {}

void display_hal_round_area(int32_t* x1, int32_t* y1, int32_t* x2, int32_t* y2) {
    (void)x1; (void)y1; (void)x2; (void)y2;
}
