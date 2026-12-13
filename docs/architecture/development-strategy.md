---
type: doc
status: done
area: project
tags: [development,strategy]
---

# Development Strategy — PSP-latro

**Historical** — Session lessons; its asset-pipeline section is superseded by docs/ASSETS.md. Dated record (2026-08-09); it reads as what was found then, not as guidance now.

## Lessons from this session

| Mistake | Impact | Fix |
|---------|--------|-----|
| Modified game code while testing fonts | Broke working game, hard to revert | Keep font test separate; only touch game after test proves approach |
| Multiple simultaneous changes | Couldn't isolate which change caused what | **One change, build, verify** before next change |
| Surface-level fixes (forcing flags, fallbacks) | Delayed finding real root cause | Trace the full chain before fixing |
| Implemented first, documented after | Specs described what we built, not what we planned | **Write spec first**, implement to match |
| Used ZSTACK without understanding layout override | Wasted hours on wrong approach | Map code flow (build→layout→update→draw) before modifying |

## Recommended workflow

```
1. SPEC  →  Write/update the specification document
2. PLAN  →  Identify which files change and how
3. CODE  →  Make ONE focused change
4. BUILD →  Compile and check for errors
5. TEST  →  Verify in PPSSPP
6. COMMIT →  Commit with a clear message
```

## The font test is the reference

`tests/font_test.c` is the **pixel-level reference implementation** for the sidebar.
Its hardcoded `CX[]`/`CY[]` arrays are the ground truth for where every label goes.

The game's `ui_update_sidebar_data()` function at `sidebar.c:136` has the same
positions (mapped by userdata). This is the **single point of truth** in the game.

## Current known-good state

| System | Status | File |
|--------|--------|------|
| Sidebar background texture | ✅ Loads from filesystem | `assets/generated/svg-out/sidebar_ingame.png` |
| Atari Small 3×6 BMFont | ✅ Loads (XML format) | `assets/runtime/fonts/font_atarismall.fnt` + `.png` |
| TINY font assignments | ✅ In sidebar baked path | `src/ui/sidebar.c` (d46b56b) |
| Update function positions | ✅ Match SVG layout | `src/ui/sidebar.c:136-161` |
| Draw sidebar overlays | ✅ Draws baked texture | `src/ui/sidebar.c:35-53` |

## Next step for the sidebar

The sidebar currently has TWO complete rendering paths (baked ZSTACK + non-baked
VBOX). The ZSTACK path works correctly when all conditions are met (texture loaded,
font loaded, update function running).

The single change needed:
1. In `sidebar.c`, create ONE set of nodes inside a ZSTACK
2. Give every node the correct userdata
3. Remove the VBOX path entirely (it's dead code now)
4. The update function positions everything each frame

This is ~30 lines of change — remove the else branches, keep the if blocks.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
