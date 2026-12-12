---
type: change
status: archived
area: build
tags: [chg, unit,test,linux,link]
created: |
---

# CHG-1389-unit-test-linux-link

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-12 |
| Last updated | 2026-09-12 |
| Owner | build agent |

## Context

Two unit-test targets build on macOS but cannot link on Linux, so the `unit-tests` CI job
could never reach its run phase. Neither failure had ever been seen, because the job died
earlier three times over: the duplicate-globals link error (#1381 → PR #1386), then the
missing Pillow dependency (#1387 → PR #1388). Each fix revealed only the next defect.
CI could never show the whole set; a local Linux mirror can.

Both failures are platform-specific in a way macOS cannot reproduce at all. The Darwin
branch of `tests/unit/Makefile` drops both sanitizers and links with `-dead_strip`; Linux
builds with `-fsanitize=address,undefined` and links with `-Wl,--gc-sections`.

**Site 1 — `test_shop_screen` (`tests/unit/Makefile:544`): `undefined reference to 'game_draw_voucher_hint'`.**
`src/screen/shop.c:128` defines `g_shop_hint_dispatch`, a `static const` table of function
pointers whose entries include `game_draw_voucher_hint` (`src/draw_hints.c:209`). Under ASan
every global is registered, which keeps that table's relocations alive, so `--gc-sections`
cannot drop the section and the symbol must resolve. On macOS there is no ASan, so
`-dead_strip` removes the unreferenced table and the link never needs the symbol. The target
links no draw TU *by design* — `tests/unit/test_shop_screen.c`'s own header says
"draw/build/update stay out (need the full render + game link set)".

**Site 2 — `test_draw_ui` (`tests/unit/Makefile:535`): `multiple definition of 'bg_tune_get_effective'`** —
`src/bg_tune.c:103` (linked via `DUI_SRCS`) versus `tests/unit/test_draw_ui.c:33`, a strong
stub written back when `bg_tune.c` was not part of the target's source list. Last survivor of
the #1381 class: a test-side strong definition of a symbol the same link also pulls from its
owning TU. Nothing in the test calls it (grep-verified), so it was dead weight.

## Approach

- **Site 1:** add a weak stub for `game_draw_voucher_hint` to `tests/unit/test_stubs.c`, the
  file that exists for exactly this seam (it already weak-stubs `ui_blind_select_draw` and
  `graphics_make_color`). Linking `../../src/draw_hints.c` instead would drag the full draw,
  font and texture chain into a shop-screen geometry test.
- **Site 2:** delete the test-side definition. Its owner `src/bg_tune.c` is linked, so the
  real function is available; `bg_tune_morph_progress` stays in the test (not owned by
  `bg_tune.c`).
- **Adjacent defect fixed:** `docs/changes/TEMPLATE.md`'s context-sync checklist still pointed
  at `.opencode/...` paths deleted by the platform retirement (#1384), so the list was
  unfollowable. Repointed at `docs/project/{CONTEXT,REFERENCES,WORKFLOWS}.md` and dropped the
  per-role bullet (no such file exists any more).

## Tasks

- [x] Weak-stub `game_draw_voucher_hint` in `tests/unit/test_stubs.c` (issue #1389)
- [x] Remove the duplicate `bg_tune_get_effective` definition from `tests/unit/test_draw_ui.c`
- [x] Repoint the CHG template's context-sync checklist at the post-#1384 paths

## Verification

- [x] **Linux, exact CI job mirrored in a container** (ubuntu:24.04, gcc 13, `build-essential`,
      `libzip-dev`, `python3-pil`), from `make -C tests/unit clean`: `MAKE_EXIT=0`,
      `RUN_EXIT=0`, `All suites passed`, 101 PASS / 0 FAIL — zero undefined references, zero
      duplicate definitions. First time the run phase has ever executed on Linux.
- [x] **Sanitizers (ASan + UBSan) were on** for that run — no ASan or leak reports. UBSan
      reports 2 recoverable out-of-bounds reads (`src/entity_event.c:618,623`, index −1);
      they do not fail the job (UBSan recovers by default) and are filed as #1390.
- [x] macOS: `make -C tests/unit test_draw_ui test_shop_screen` — both build and pass.
- [x] CHG gate: `bash scripts/check-chg-record.sh` — passes.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- The class is now closed by construction: with the sanitizers that pin globals, any target
  that links a TU holding a table of function pointers must resolve every entry. #1379
  (`test_input_matrix`) and #1380 (card render) were earlier members of the same family.
- Reproduction recipe (Linux mirror of the CI job, including sanitizers) is recorded in the
  `psp-latro-tests` skill rather than committed here.
- Follow-up: #1390 — `event_init_show_number` indexes `hand.cards[]`/`played_hand.cards[]`
  with `event->card_index` (−1 sentinel) without the guard its sibling
  `aux_automated_event_get_card_draw` (`src/automated_events.c:141`) applies.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
