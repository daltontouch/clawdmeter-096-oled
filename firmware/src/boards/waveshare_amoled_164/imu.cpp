#include "../../hal/imu_hal.h"

// QMI8658 is populated on the kit (I2C 0x6B) but rotation is off on this
// narrow portrait panel, so the IMU stays uninitialized.

void    imu_hal_init(void) {}
void    imu_hal_tick(void) {}
uint8_t imu_hal_rotation_quadrant(void) { return 0; }
