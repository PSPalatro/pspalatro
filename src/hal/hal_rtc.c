#include "global.h"
#include "hal_rtc.h"
#include <psprtc.h>

void hal_rtc_get_tick(uint64_t *out) {
    sceRtcGetCurrentTick(out);
}

void hal_rtc_get_tick_resolution(uint32_t *out) {
    *out = sceRtcGetTickResolution();
}
