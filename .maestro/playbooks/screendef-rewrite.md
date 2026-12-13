# ScreenDef Rewrite

## Role: UI Developer / Screen Programmer

PSP-latro's ongoing ScreenDef rewrite — replacing ad-hoc screen drawing with a declarative ScreenDef array pattern.

## Context

The ScreenDef system replaces per-screen `if/else` chains with a data-driven approach:
- Screen behavior defined as `ScreenDef` arrays
- Each entry has: type, position, action, and optional callback
- Draw logic is unified through the ScreenDef interpreter

## Affected files (check before touching)

- `src/screen/` — ScreenDef definitions
- `src/ui/ui.c` — UI tree framework
- `src/ui/ui_screens.h` — ScreenDef type definitions
- `src/draw_core.c` — Top-level render loop
- `src/graphics.c`, `src/graphics_api.h` — Graphics primitives
- `src/ingame.c` — In-game screen

## Rules

1. Check for concurrent work on these files before starting
2. Each screen gets its own `ScreenDef` array
3. Keep the draw layer unified — no per-screen special cases
4. Verify layout in PPSSPP after every change

## Tasks

- [ ] Define ScreenDef array for target screen
- [ ] Implement screen behavior callbacks
- [ ] Wire into screen state machine
- [ ] Build: `make clean && make -j$(nproc)`
- [ ] Run tests: `make -C tests/unit run`
- [ ] Verify in PPSSPP — check layout and interactions
