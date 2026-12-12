---
type: doc
status: done
area: build
tags: [pspsdk, psp, sdk]
priority: p0
---

# PSP SDK Reference

**Reference** — PSP SDK reference: the APIs, the memory model and the build system.

**TL;DR:** PSP SDK provides the APIs for PSP homebrew development. This project uses PSPSDK (pspdev) for building.

## Overview

PSP SDK (PSPSDK) is the official SDK for PSP homebrew development. This project uses it via the `pspdev` toolchain.

## Quick Reference

### Build Commands

```bash
# Full build
make

# Clean
make clean

# Build with QA markers
make PSP_LATRO_QA_INPUT=1

# Check version
make version
```

### Key Make Variables

| Variable | Description |
|----------|-------------|
| `PSP_EBOOT_TITLE` | Game title in EBOOT |
| `VERSION_TAG` | Version display string |
| `PSP_LATRO_QA_INPUT` | Enable QA input logging |

## Memory Model

### VRAM (Video RAM)

- **Size:** 4 MB
- **Address:** `0x04000000-0x04FFFFFF`
- **Usage:** Framebuffer, textures, display lists

### User Memory

- **Size:** 32 MB (configurable)
- **Address:** `0x08800000-0x08FFFFFF`
- **Usage:** Game code, data, heap

### Memory Allocation

```c
// Allocate from user memory
void *ptr = malloc(size);

// Allocate from VRAM (for GPU)
void *vram = vrelptr(vmalloc(size));
```

## Key APIs

### Display

```c
// Initialize display
sceDisplayInit();

// Set framebuffer
sceDisplaySetFrameBuf(void *topaddr, int linesize, int pixelsize, int sync);

// Get frame timing
sceDisplayGetFrameBuf(void **topaddr, int *linesize, int *pixelsize, int sync);
```

### Input

```c
// Read pad state
sceCtrlReadBufferPositive(SceCtrlData *pad, int count);

// Check button press
if (pad->Buttons & PSP_CTRL_CROSS) {
    // Cross button pressed
}
```

### Audio

```c
// Initialize audio
sceAudioInit();

// Play audio
sceAudioChReserve(channel, samples, format);
sceAudioOutputBlocking(channel, vol, buf);
```

### File I/O

```c
// Open file
int fd = sceIoOpen("ms0:/PSP/SAVEDATA/file.bin", PSP_O_RDONLY, 0);

// Read file
sceIoRead(fd, buffer, size);

// Close file
sceIoClose(fd);
```

## Build System Integration

### Makefile Structure

```makefile
# PSP build flags
PSP_EBOOT_TITLE = PSPalatro $(VERSION_TAG)
PSP_EBOOT_SFO = PARAM.SFO

# EBOOT media are our own art, generated and committed (#2634)
PSP_EBOOT_ICON = assets/generated/svg-out/eboot_icon.png
PSP_EBOOT_PIC1 = assets/generated/svg-out/eboot_bg.png

# Unity build
UNITY_SRC = $(wildcard src/*.c src/hal/*.c src/ui/*.c)
OBJS = src/main.o
```

`PSP_EBOOT_ICON` (ICON0, 144×80) and `PSP_EBOOT_PIC1` (PIC1, 480×272) must both be PNGs. The PNGs are generated from `assets/generated/svg/*.svg` by `tools/svg2psp.sh` into `assets/generated/svg-out/` and committed, so a clean checkout packs an icon and a background without the game's press kit; regenerate one with `make assets/generated/svg-out/eboot_icon.png`.

`PACK_PBP` runs through `tools/pack-pbp-checked.sh`, which **refuses** a PBP whose ICON0 is empty or not a PNG — `PSP_EBOOT_ICON = NULL` is a failed build, not a way to skip the icon. To use different art deliberately, override on the command line:

```bash
make PSP_EBOOT_ICON=assets/ICON0.PNG PSP_EBOOT_PIC1=assets/PIC1.PNG
```

### Compiler Flags

```bash
# PSP-specific flags
-Wall -Wno-unused-label -G0 -Ofast

# Include paths
-Isrc -Isrc/hal -Isrc/ui
```

## Common Patterns

### Frame Timing

```c
// Wait for VSync
sceDisplayWaitVblankStart();

// Target 60 FPS
#define FRAME_TIME (1000000 / 60)
```

### Button Debounce

```c
static SceCtrlData old_pad;

void update_input() {
    SceCtrlData pad;
    sceCtrlReadBufferPositive(&pad, 1);
    
    // Detect new press (not held)
    int pressed = pad.Buttons & ~old_pad.Buttons;
    
    old_pad = pad;
}
```

### Memory Debugging

```c
// Check memory usage
int free = sceKernelTotalFreeMemSize();
printf("Free memory: %d bytes\n", free);
```

## Resources

- [PSPSDK Documentation](https://pspdev.github.io/pspsdk/)
- [PSP Homebrew Wiki](https://pspwiki.com/)
- [PSP Dev Forum](https://psp-dev.org/)

## See Also

- [[docs/pspsdk/memory|Memory Model]]
- [[docs/pspsdk/building|Build System]]
- [[docs/ARCHITECTURE|Architecture]]
- [[HOME|Back to Home]]
