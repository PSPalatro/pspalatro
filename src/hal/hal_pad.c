#include "global.h"
#include "hal_pad.h"
#include <pspctrl.h>

static SceCtrlData g_sce_pad;

void hal_pad_init(void) {
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
}

void hal_pad_read(PadState *out) {
    sceCtrlReadBufferPositive(&g_sce_pad, 1);
    out->Buttons = g_sce_pad.Buttons;
    // Convert uint8_t [0,255] to int8_t [-128,127] centered at 0
    out->Lx = (int8_t)((int)g_sce_pad.Lx - 128);
    out->Ly = (int8_t)((int)g_sce_pad.Ly - 128);
}

// #1078: raw readout for the DEBUG HUD. Returns the last frame's un-centered
// Lx/Ly (0..255, ~128 = stick rest) and the raw button bits BEFORE
// input_update's analog→dpad injection, so a bench operator can record idle
// drift / ghost presses on real hardware. Any arg may be NULL.
// DEBUG-only: release builds don't ship the dead function (no gc-sections
// in the PSP link, so an unused body would change the release binary).
#ifdef DEBUG
void hal_pad_get_raw(int *lx, int *ly, uint32_t *buttons) {
    if (lx) *lx = g_sce_pad.Lx;
    if (ly) *ly = g_sce_pad.Ly;
    if (buttons) *buttons = g_sce_pad.Buttons;
}
#endif
