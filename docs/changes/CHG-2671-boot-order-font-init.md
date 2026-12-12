---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2671-boot-order-font-init

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-04 |
| Last updated | 2026-12-04 |
| Owner | build agent |

## Context

On hardware the boot screen drew two faults from one cause: the progress text rendered as **solid
white blocks**, and on some launches the whole frame was **doubled with shifted colours**.

`archive_open()` draws "Opening archive ..." at `main.c:370`, but `graphics_init()` ran at `:553`
and `game_init_draw_load_fonts()` at `:559`. So the first text went out with no display buffer
configured and no font atlas resident: glyph quads sampled an empty page (white blocks), and the
frames went through display state the code had never set (the doubled image). It is intermittent
because nothing in that window is deterministic — the same build showed it on the second launch and
not the first.

## Approach

- Move `graphics_init()` and `game_init_draw_load_fonts()` to the top of `init_more_stuff()`, before
  the first `game_draw_loading_text()` and before `archive_open()`. The fonts load from files beside
  the EBOOT (`graphics_load_bmfont_from_file`), not from the archive, so they can move ahead — which
  keeps the progress text instead of deleting it.
- Remove the later duplicate calls: re-running `graphics_init()` after the loader has drawn would
  wipe the texture table and any atlas already bound.
- Add a guard in `graphics_show_loading_text()`: if the font slot is invalid or not resident, draw
  nothing. A failed font load should cost the progress text, never produce garbage glyphs.

Trade-off considered: guarding alone (option 2 in #2671) is smaller but loses the loading feedback
that exists to cover the slowest step — the archive open.

## Tasks

- Move the two init calls ahead of `archive_open()`; delete the duplicates.
- Guard the loading-text path against an invalid or non-resident font.
- Verify the sequence still completes and the menu renders.
- Add `scripts/check-boot-order.py`: the ordering invariant as a fast-lane check, because neither
  `main.c` nor `graphics.c` is linked by a host suite and PPSSPP tolerates the state that broke the
  hardware. It asserts the two init calls precede `archive_open()` inside `init_more_stuff()`, and
  that the loading-text path guards on a resident font. Comments are stripped first: the first
  version matched `archive_open(` inside a comment and reported the fixed tree as broken.

## Verification

- [x] `make DEBUG=1 EBOOT.PBP PSP_BASE=PSGame` builds (10,981,416 B)
- [x] PPSSPP boot: full init sequence in the log (`archive_open`, `game_init_logic`, `game_init_draw`,
      `audio_init_music_contexts`, `event_init`) and 9 menu frames at `stg: 0` — no regression
- [x] Guard: `graphics_show_loading_text` returns early when the font is not resident
- [x] `scripts/check-boot-order.py`: fails on the pre-fix tree (both calls absent from
      `init_more_stuff()`, no font guard) and passes on this one — checked both ways
- [x] Wired into the fast lane as a hard check (`check-boot-order`)
- [x] `make edit-gate`: build ok, mapped suites pass. Exit **3 = coverage gap** for `src/main.c` and
      `src/graphics.c`, and no host suite applies: `main.c` is the PSP entry point (never compiled
      with `-DHOST_TEST`) and `graphics.c` drives the GU, which has no host back end. The assertion
      for this change is the boot sequence itself — the PPSSPP run above, and the hardware check below
- [ ] Hardware: boot text renders as text, and the doubled frame does not return

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
