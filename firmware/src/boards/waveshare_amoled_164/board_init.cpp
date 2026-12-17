#include "board.h"
#include <Arduino.h>
#include <Wire.h>

// No IO expander. LCD_RESET is a direct GPIO that also drives the touch
// controller's reset line, so a single pulse here brings both the CO5300
// and the FT3168 out of reset before display_hal_init / touch_hal_init.
extern "C" void board_init(void) {
    pinMode(LCD_RESET, OUTPUT);
    digitalWrite(LCD_RESET, LOW);
    delay(10);
    digitalWrite(LCD_RESET, HIGH);
    delay(50);  // CO5300 needs ~10ms post-reset; FT3168 a bit longer

    Wire.begin(IIC_SDA, IIC_SCL);
}
