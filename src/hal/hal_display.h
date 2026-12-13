#pragma once

// ponytail: V-blank sync. Block until next vertical blank. Used in
// graphics.c end-of-frame to avoid tearing.
void hal_display_wait_vblank(void);
