---
name: lua-to-c-psp
description: "Guidance for porting or translating Lua game code into idiomatic C for PSP targets. Use when converting Lua modules to C, mapping LÖVE APIs to PSP equivalents, or deciding between port vs embed approaches."
---

# Lua → C (PSP)

**Reference** — LOVE/Lua to C porting decisions and the API mapping.
## When to use
- Porting gameplay code to native C for performance or size
- Replacing hot paths (tight loops, physics, AI) with C implementations  
- Rewriting LÖVE-dependent code for PSP-native renderer
- Creating native modules replacing Lua-only subsystems

## Decision flow

1. **Decide approach**: embed Lua (heavy metaprogramming, dynamic features) vs rewrite to C (hot loops, numeric)
2. **Inventory**: classify each Lua module as logic-only, engine-heavy, data-only, or meta-programming
3. **Map APIs**: LÖVE → PSP equivalents (see API mapping examples below)
4. **Implement**: scaffold C headers/impls in `src/` and `include/`
5. **Build & test**: `make`, then smoke test on PPSSPP

## API mapping examples

| LÖVE API | PSP equivalent |
|----------|---------------|
| `love.graphics.newImage` | `sprite_load()` |
| `love.graphics.draw` | `sprite_draw()` |
| `love.graphics.setColor` | `graphics_set_color()` |
| `love.audio.newSource` | `sound_manager_load/play()` |
| `love.timer.getDelta` | `psp_timer_get_delta()` |
| `math.random` | `rand()` |
| `coroutine.*` | explicit state machine or embedded Lua |

## References
- `docs/ARCHITECTURE.md` — project architecture and module structure
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
