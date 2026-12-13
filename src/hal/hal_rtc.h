#pragma once

#include <stdint.h>

// ponytail: tick counter. Used for FPS measurement in draw_core.c.
void hal_rtc_get_tick(uint64_t *out);
void hal_rtc_get_tick_resolution(uint32_t *out);
