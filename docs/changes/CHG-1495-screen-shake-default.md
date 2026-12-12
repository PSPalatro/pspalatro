---
type: change
status: archived
area: ui
tags: [chg, screen,shake,default]
created: |
---

# CHG-1495-screen-shake-default

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

The shipped default screen shake in the port is 5× weaker than the reference:
`src/game_settings_load.c` defaults to slider 1, which yields `1·0.3 = 0.3`,
while the reference defaults to slider 50, which yields `50/100·3 = 1.5`.

## Approach

Default the slider to **5** (reference-equivalent) in both fallback sites:

- `src/game_settings_load.c:334`
- `src/game_state.c:16`

Keep the existing `0–10` slider mapping unchanged.

The initializer is the effective default: the loader clamps `screen_shake` to
`0..10` while parsing (`src/game_settings_load.c:127`), so the sanitize branch can
only see an out-of-range value set by code, never one read from `settings.ini`.
Both sites are still changed — leaving the sanitize guard at 1 would make it the
one place in the tree that still holds the old value.

The one-token change also reflows the `g_settings` initializer
(`src/game_state.c:6-35`): the staged clang-format gate formats the enclosing brace
block, and the hand-packed `8, 4, 3, 0, 5, 2, 2, 2,` row is not what the formatter
emits at `ColumnLimit: 120`. The values are unchanged — compared entry by entry
against `main`, all 28 initializer entries match except the `screen_shake` slot
(`true` → `5`).

## Tasks

- [x] Change out-of-range fallback `1 → 5` in `src/game_settings_load.c`
- [x] Change startup default `1 → 5` in `src/game_state.c`
- [x] Fix comment in `src/shake_math.c`
- [x] Update host test oracle values in `tests/unit/test_shake.c`

## Verification

- [x] `make -C tests/unit test_shake` + `./tests/unit/test_shake` passes — the
      `(a)`, `(c)` and `(d)` oracles move with the default (`shake_amt` 0.3 → 1.5)
      and `(b)` now asserts the default slider's own value
- [x] `make -C tests/unit run` — every suite passes; the setting is a per-frame
      read, so nothing else in the tree is keyed to the old value
- [x] `bash scripts/check-chg-record.sh` passes
- [ ] **No capture measured the rendered delta, and a stage-entry frame cannot**:
      shake is applied to the background only while `g_jiggle` or
      `g_curr_vibration` is non-zero and only outside menu/shop/game_over/you_win
      (`src/draw_core.c:886-897`), so a golden frame carries no shake event to
      scale. The claim this change rests on is the host one — the default is 1.5,
      the reference's `50/100*3`, up from 0.3.
- [x] The shipped default itself is unasserted — **closed by #1950**. `test_shake`
      links the weak `g_settings` in `test_stubs.c`, so it proves the math for a
      given slider value, not that the initialiser in `src/game_state.c:24` holds 5.
      `test_game_state` links `src/game_state.c` itself, so it sees the real
      struct; `test_shipped_screen_shake_default` asserts `screen_shake == 5`
      there, first in `main` so nothing has written the field. Measured control:
      setting the initialiser to 1 aborts the suite on that assertion.
- [x] **The LOAD path is a separate gap, now closed.** #1950 pins the value the
      initialiser ships; nothing pinned what `game_init_load_file_values()` does
      to the field on a real load — the ini round trip, the out-of-range
      sanitization fallback at `src/game_settings_load.c:333`, or the absent key.
      Those are different lines with different failure modes, so #1950 going green
      says nothing about them. `test_screen_shake_settings` in
      `tests/unit/test_settings_load.c` covers all three, deliberately reaching the
      sanitization path by OMITTING the key (the parser clamps what it reads to
      0..10, so writing an invalid value would exercise the clamp instead).

      Measured controls, both by rebuilding:

      | mutation | result |
      |---|---|
      | baseline | rc=0 |
      | default in `game_settings_load.c` reverted 5 → 1 | rc=-6 |
      | only the out-of-range fallback reverted 5 → 1 | rc=-6 |
      | restored | rc=0 |

      Recovered from a nested Hermes worktree that held it unpushed on no remote;
      see `docs/audit/` for the branch triage that found it.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
