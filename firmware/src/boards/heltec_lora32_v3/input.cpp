#include "../../hal/input_hal.h"
#include "board.h"
#include <Arduino.h>

// Optional external push button on GPIO 7 -> GND (internal pull-up, active
// LOW) is the PRIMARY role: hold to send HID Space (voice-mode PTT). With
// nothing wired the pull-up keeps it HIGH, so it simply never reports held.
// PRG (GPIO 0) stays in the PWR role (power.cpp). No SECONDARY button.

void input_hal_init(void) {
    pinMode(BTN_PTT_GPIO, INPUT_PULLUP);
}

bool input_hal_is_held(InputButton btn) {
    if (btn == INPUT_BTN_PRIMARY) {
        return digitalRead(BTN_PTT_GPIO) == LOW;
    }
    return false;
}
