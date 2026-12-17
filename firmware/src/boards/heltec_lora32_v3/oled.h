#pragma once
#include <SSD1306Wire.h>

// Board-private handle to the SSD1306 driver owned by display.cpp. The board's
// text UI (oled_ui.cpp) draws through this directly — the 128x64 1-bit panel
// is too small for the shared LVGL UI, so LVGL's flush is a no-op here.
SSD1306Wire& oled_display(void);
