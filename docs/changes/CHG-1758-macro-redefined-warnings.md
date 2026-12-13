---
type: change
status: archived
area: project
tags: [chg, types, colors, warnings, build]
created: 2026-09-22
---

# CHG-1758-macro-redefined-warnings

| Field | Value |
|-------|-------|
| Created | 2026-09-22 |
| Last updated | 2026-09-22 |
| Owner | owner |
## Context

A host build emitted ~1500 `-Wmacro-redefined` warnings. `COLOR_YELLOW` was
defined three times (`src/types.h:335` as `0xFF49B3EF`, `src/types.h:387` as
`COLOR_GAME_GOLD`, plus `src/colors.h`) and `COLOR_DARK_GREY_2` twice
(`src/types.h:382` without `u` suffix, `src/colors.h:138` with it). Every TU
paid the warning, burying real ones — the same log's `-Wswitch` notes
(unhandled `GAME_STAGE_GAME_OVER`/`YOU_WIN` in `game_state.c`, unhandled
substages) and `-Wunused-variable` notes (`g_shake_bg_*` in `draw_core.c:883`)
were invisible in the noise.

## Change

- `src/types.h`: removed the duplicate `#define COLOR_DARK_GREY_2 0xFF444444`
  (both the first block at line 329 and the second at line 382) and the
  duplicate `#define COLOR_YELLOW 0xFF49B3EF` (line 384). The canonical
  definitions live in `src/colors.h` (`COLOR_DARK_GREY_2 0xFF444444u` at
  line 138; `COLOR_YELLOW` is `COLOR_GAME_GOLD` via the G.C. palette).
- Active values are unchanged: `COLOR_YELLOW` was already `COLOR_GAME_GOLD`
  (the later definition won), and `COLOR_DARK_GREY_2` differs only by the `u`
  suffix (same numeric value).

## Verification

- [x] `git merge-base --is-ancestor 29afe7d3 github/main` — fix is on the
      integration line
- [x] `grep -c "define COLOR_YELLOW\b" src/types.h` → 0 (was 2)
- [x] `grep -c "define COLOR_DARK_GREY_2\b" src/types.h` → 0 (was 2)
- [x] `grep -c "define COLOR_DARK_GREY_2\b" src/colors.h` → 1 (canonical home)
- [x] Issue #1758 CLOSED on GitHub (2026-09-22)

## Notes

The uncovered `-Wswitch`/`-Wunused` notes (unhandled `GAME_STAGE_GAME_OVER` /
`YOU_WIN` in `game_state.c`, unhandled substages, `g_shake_bg_*` in
`draw_core.c:883`) are filed as separate issues rather than fixed blind here.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
