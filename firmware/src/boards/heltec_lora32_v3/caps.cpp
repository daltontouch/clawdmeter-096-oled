#include "../../hal/board_caps.h"
#include "board.h"

static const BoardCaps caps = {
    .name = BOARD_NAME,
    .width = LCD_WIDTH,
    .height = LCD_HEIGHT,
    // PRIMARY is the optional external GPIO 7 button (input.cpp); PRG plays
    // the PWR role (power.cpp) and isn't counted here.
    .button_count = (uint8_t)(1 + BOARD_HAS_SECONDARY_BUTTON),
    .has_rotation = (bool)BOARD_HAS_ROTATION,
    .has_battery  = (bool)BOARD_HAS_BATTERY,
    .has_imu      = (bool)BOARD_HAS_IMU,
    // No touch and no brightness worth cycling on a mono OLED: PWR short
    // press flips between the Clawd splash and the usage screen instead.
    .pwr_toggles_splash = true,
};

const BoardCaps& board_caps(void) { return caps; }
