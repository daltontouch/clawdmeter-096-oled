#include "../../hal/touch_hal.h"
#include "../../hal/imu_hal.h"
#include "../../hal/sound_hal.h"
#include "../../hal/input_hal.h"
#include "board.h"

// HAL pieces this board doesn't have hardware for.

// No touch panel.
void touch_hal_init(void) {}
void touch_hal_read(uint16_t* x, uint16_t* y, bool* pressed) {
    *x = 0;
    *y = 0;
    *pressed = false;
}

// No IMU.
void    imu_hal_init(void) {}
void    imu_hal_tick(void) {}
uint8_t imu_hal_rotation_quadrant(void) { return 0; }

// No speaker.
void sound_hal_init(void) {}
void sound_hal_tick(void) {}
void sound_hal_play_reset(void) {}
