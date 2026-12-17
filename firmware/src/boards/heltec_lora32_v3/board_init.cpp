#include "board.h"
#include <Arduino.h>
#include <Wire.h>

// Power the OLED through the Vext rail, hard-reset the SSD1306, and bring up
// the I2C bus it sits on. Must run before display_hal_init(): with Vext off
// or RST held low the panel never ACKs and stays dark.
extern "C" void board_init(void) {
    pinMode(STATUS_LED, OUTPUT);
    digitalWrite(STATUS_LED, LOW);

    pinMode(VEXT_CTRL, OUTPUT);
    digitalWrite(VEXT_CTRL, LOW);       // Vext ON (active LOW)
    delay(100);

    pinMode(OLED_RST, OUTPUT);
    digitalWrite(OLED_RST, LOW);
    delay(20);
    digitalWrite(OLED_RST, HIGH);
    delay(20);

    Wire.begin(OLED_SDA, OLED_SCL, OLED_I2C_HZ);
}
