#include "global.h"
#include "hal_display.h"
#include <pspdisplay.h>

void hal_display_wait_vblank(void) {
    sceDisplayWaitVblankStart();
}
