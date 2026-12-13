---
type: doc
status: deprecated
area: health
tags: [code-health, historical]
---

# Code Health Audit — standardization / refactoring / modularisation

**Historical** — Code health audit — standardisation, refactoring, modularisation. Dated record (2026-08-14); it reads as what was found then, not as guidance now.
Audited 2026-08-07 (analysis phase, post v0.2-beta). Methods: full source read
(`explorer`) + OpenLore structural index (call graph, fan-in, volatility). All
findings filed as v1.0 issues.

## Structural picture (OpenLore)

- **Center of gravity = UI tree core**: `ui_add_child` (fanIn 48), `ui_destroy` (40),
  `ui_layout` (40), `ui_build_focus_list` (21), `ui_focus_first_visible` (19) — all in
  `src/ui/ui.c` (2787 L), all "high volatility" (101 commits each). Largest production
  region: 88 members / 27 files.
- **Dispatch hub**: `draw_core.c::game_draw` region (64 members / 25 files) connects
  screens ↔ UI ↔ graphics.
- **Layering is clean**: no game→graphics calls, no draw→game-mutator calls, no direct
  `g_game_state` writes from screen/UI files (verified + confirmed by region map).
- **Test chokepoints** (`reset_state` hubs) are test-internal — not a production smell.

## Ranked findings

| # | Item | Impact | Effort | Issue |
|---|---|---|---|---|
| 1 | Dedup `entity_event.c` location→container switch ×5 → `event_location_draw_obj()` helper (off-by-one array bug surface) | High | Low | #830 |
| 2 | Dead code: 41 grep-verified zero-caller functions + whole `anim_track.c` module (~500-700 L) | Medium | Low | #829 |
| 3 | Split `src/ui/ui.c` god file (2787 L): tree-core vs builders/overlays; dedup `ui_def.c` create-link sequence (builder vs diff-apply) | High | Medium-High | #831 |
| 4 | `save.c` (808 L): 5 hand-rolled magic/version/checksum envelopes (only some use `save_blob`) + 5 subsystems in one file | Medium-High | Medium | #833 |
| 5 | Rendering layer untested: `graphics.c` 1794 L, `draw_*` family, `audio.c` 702 L — no Makefile test refs (SFX only exercised via stubs in scoring/shop/hover suites) | Medium | High | #835 |
| 6 | Hygiene batch: `foo()` → `foo(void)` (~90 sites), 29 redundant dual-guard headers, dead decls in `save.h`/`ui.h`, stale skill-doc size tables | Low | Trivial | #834 |

## Verified non-issues

- Marker hygiene good: 3 TODO (voucher discovery — in #824, language overlay), 0 FIXME, no real HACK.
- `game_types.h` (1545 L) is 239 `#define` type ids — documented decision, not bloat.
- Dual RNG wrapper families are dead — they are part of the dead-code sweep, not a live duplication.

## Sequencing

Cheap wins first: #829 dead code → #830 dedup → #834 hygiene. Then #833 save
modularisation (before any save-format feature work). #831 UI split is the big one —
schedule alongside UI feature work (endless/stats screens) to amortize churn. #835
tests can ride along with rendering work.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
