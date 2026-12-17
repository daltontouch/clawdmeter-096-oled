#include "../../hal/sound_hal.h"

// AMOLED-1.64 has no codec, amp, or buzzer. Session-reset chime is a no-op.

void sound_hal_init(void) {}
void sound_hal_tick(void) {}
void sound_hal_play_reset(void) {}
