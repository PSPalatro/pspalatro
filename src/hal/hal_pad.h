#pragma once

#include <stdint.h>

// ─── PadState struct (abstract, but defined here for simplicity) ──────────

typedef struct {
    uint32_t Buttons;
    int8_t Lx;
    int8_t Ly;
} PadState;

// ─── Function prototypes ────────────────────────────────────────────────

void hal_pad_init(void);
void hal_pad_read(PadState *out);

// #1078: raw last-sampled pad state for the DEBUG HUD — un-centered [0,255]
// analog + pre-injection button bits. hal_pad_read centers Lx/Ly by -128 and
// input_update injects analog→dpad before the game sees Buttons, so neither
// is the raw silicon readout; the bench needs these to measure idle drift
// (stick at rest) and ghost presses (buttons firing without input).
void hal_pad_get_raw(int *lx, int *ly, uint32_t *buttons);
