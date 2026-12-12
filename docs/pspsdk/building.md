---
type: doc
status: done
area: build
tags: [pspsdk, build, makefile]
priority: p1
---

# PSP Build System

**Reference** — how this repo's Makefile builds: targets, flags, and the unity build.

**TL;DR:** Uses Makefile with PSPSDK toolchain. Unity build combines all C files into one compilation unit.

## Overview

The build system compiles C code into a PSP executable (EBOOT.PBP) using the `pspdev` toolchain.

## Quick Start

```bash
# Full build
make

# Clean
make clean

# Build with version
make version

# Build with QA markers
make PSP_LATRO_QA_INPUT=1
```

## Makefile Structure

### Key Variables

```makefile
# Project
PSP_EBOOT_TITLE = PSPalatro $(VERSION_TAG)

# Sources
UNITY_SRC = $(wildcard src/*.c src/hal/*.c src/ui/*.c src/input/*.c src/screen/*.c)
UNITY_HDR = src/draw_api.h src/game_types.h src/debug_log.h

# Objects
OBJS = src/main.o $(TEX_GEN_DIR)/tex_manifest.o

# Build flags
CFLAGS = -Wall -Wno-unused-label -G0 -Ofast
```

### Unity Build

All C files are included into `src/main.c`:

```c
// src/main.c includes:
#include "callbacks.c"
#include "archive.c"
#include "game.c"
// ... etc
```

**Why unity build:**
- Faster compilation (single pass)
- Better optimization (whole-program analysis)
- Simpler dependency tracking

### Texture Generation

```makefile
# Generate texture manifests from PNGs
$(TEX_GEN_DIR)/tex_manifest.c: $(wildcard assets/*.png)
    scripts/gen-tex-manifest.sh
```

## Build Targets

| Target | Description |
|--------|-------------|
| `make` | Build EBOOT.PBP |
| `make clean` | Remove build artifacts |
| `make version` | Print version info |
| `make status` | Generate project status |
| `make golden-update` | Update golden test frames |

## Compiler Flags

### PSP-Specific

```bash
-Wall              # All warnings
-Wno-unused-label  # Suppress unused label warnings
-G0                # No GP-relative addressing
-Ofast             # Aggressive optimization
```

### Include Paths

```bash
-Isrc              # Main source
-Isrc/hal          # Hardware abstraction
-Isrc/ui           # UI layer
-Isrc/input        # Input handling
-Isrc/screen       # Screen system
```

## Versioning

### Build Number

```makefile
VERSION_BASE := $(shell git rev-list --count HEAD)
```

**The number is the count of commits in the tree being built.**

### Version Display

```bash
make version
# Output: v2492_f14227d6
```

### EBOOT Title

```makefile
PSP_EBOOT_TITLE = PSPalatro $(VERSION_TAG)
```

## Debug Builds

### Enable QA Markers

```bash
make PSP_LATRO_QA_INPUT=1
```

**What it does:**
- Logs input to `ms0:/qa_markers.log`
- Enables debug output
- Slower performance

### Debug Logging

```bash
# Enable PPSSPP debug log
PPSSPP_LOG_LEVEL=debug open -a PPSSPPSDL build/PSP_EBOOT.PBP

# Check log
tail -f ~/Library/Logs/PPSSPP.log
```

## Troubleshooting

### Build Fails

```
ERROR: psp-gcc not found
```

**Solution:** Install pspdev toolchain:
```bash
# Install pspdev
brew install pspdev/pspdev/pspdev
```

### Out of Memory During Build

```
ERROR: Cannot allocate memory
```

**Solution:**
1. Close other applications
2. Reduce parallel builds: `make -j1`

### Version Mismatch

```
ERROR: VERSION_BASE not set
```

**Solution:** Ensure git history is available:
```bash
git rev-list --count HEAD
```

## Build Artifacts

```
build/
├── PSP_EBOOT.PBP      # Main executable
├── PARAM.SFO          # Metadata
└── EBOOT.PBP          # Backup
```

## See Also

- [[docs/pspsdk/README|PSP SDK Reference]]
- [[docs/pspsdk/memory|Memory Model]]
- [[docs/ARCHITECTURE|Architecture]]
- [[HOME|Back to Home]]
