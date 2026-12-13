---
type: change
status: archived
area: gameplay
tags: [chg, events,score,split,generated,bloat]
created: |
---

# CHG-1072-events-score-split-generated-bloat

| Field | Value |
|-------|-------|
| Created | 2026-08-16 |
| Last updated | 2026-08-16 |
| Owner | <agent> |
## Context

v1.6 research audit (PSP-26/#1054, `docs/audit/V16-RESEARCH-2026-08-15.md`,
finding 17, #1072). Two structural items:

1. **`events_score.c` god function.** `automated_event_score()` spanned
   ~1,580 of the file's 1,661 LOC: 35 `AUTO_EVENT_STAGE` /
   `AUTO_EVENT_NAMED_STAGE` labels and 60 `case JOKER_` dispatch entries.
   The state machine is stage-keyed, so the coroutine split is mechanical.
2. **`src/generated/` committed bloat.** 47 generated `.c` files = 381,926
   LOC / ~37 MB in the git tree (16 atlas files are 21,851 LOC each). Every
   commit touches the tree; diff noise and clone weight for zero
   hand-written value. The unity build only needs `tex_manifest.o` compiled
   separately.

## Approach

### Part 1 — `automated_event_score()` per-phase split

The single Duff's-device `switch` over all 42 score stages was split into 10
phase functions plus a thin stage dispatcher, all in `src/events_score.c`:

- `events_score_phase_setup`, `_pre_jokers`, `_cards`, `_hand`, `_jokers`,
  `_hand2`, `_glass`, `_discard`, `_end_played_hand`, `_end_round`.
- Each phase function is its own `AUTO_EVENT_START()`…`AUTO_EVENT_END()`
  coroutine segment over its own stage subset, sharing the explicit stage
  struct (`struct AutomatedEvent` via `g_automated_event`).
- `automated_event_score()` is now a dispatcher: routes by
  `g_automated_event->stage`, and loops while a phase falls through to the
  next one in the same call (matching the original single-switch
  same-call fall-through).
- The 4 cross-phase `AUTO_EVENT_GO_TO_STAGE` gotos (SCORE_HAND→SCORE_JOKERS,
  SCORE_JOKERS→SCORE_HAND_2, SCORE_HAND_2→CHECK_GLASS_CARDS,
  SCORE_END_PLAYED_HAND_JOKERS→SCORE_CHECK_IF_END_ROUND) became explicit
  stage-set + return handoffs — the target phase's case preamble runs the
  same leave-check the original goto label did.
- `-Wunused-label` suppressed via the same pragma pattern
  `automated_events.c` already uses (one label went unused after the goto
  conversion).

Stage bodies are byte-identical — pure code movement. The dispatcher's
`case 0:` preserves the fresh-push entry, and `AUTO_EVENT_END()` stays in the
final (end round) phase so the event pops exactly where it did before.

### Part 2 — `src/generated/` no longer committed

The 48 generated files (`tex_*.c` + `tex_manifest.c/h`) are removed from git
and regenerated at build time:

- New `TEX_GEN_DIR = build/generated`; the Makefile generates the carrays
  with the existing `tools/build_textures.py --outdir` whenever
  `assets/manifest.json`, the converter, or any PNG under `assets/` changes.
- `OBJS` and the dev build link `build/generated/tex_manifest.o`; the unity
  TU's `#include "generated/tex_manifest.h"` resolves via the added `-Ibuild`.
- `src/main.o` gets `build/generated/tex_manifest.c` as an order-only prereq
  (the header must exist before the unity compile, but touching it alone must
  not force a unity rebuild); the dev per-file rule depends on it likewise.
- `scripts/check-tex-manifest.sh` takes the generated dir as `$1` (default
  `build/generated`); `tools/build_textures.py` gained a `--gendir` option so
  `--verify`/`--selfcheck` compare against the build-dir output.
- `make test` depends on generation first (the sidebar-bake unit test
  `#include`s a carray directly).
- Test consumers updated: `test_sidebar_bake.c`, the card-render visual
  harness (`test_main.c` + its Makefile) now pull from `build/generated/`.

## Verification

### Part 1 — behavior identical

- `test_events_score` / `test_automated_events` pass, and their stdout is
  **byte-identical** old-vs-new (A/B harness built both).
- Full-coroutine differential trace (7 scenarios: plain pair, flush-five +
  jokers, steel/red-seal/gold, straight + glass + Baron/Mime, full house + 4
  jokers, win path through SCORE_END_ROUND → CASH_OUT, lose path through the
  0-hands LOST_END guard): **byte-identical** stage/score traces across all
  500k+ steps.
- Gates: `make dev` ✅ · `make -j8` ✅ · `make test` (76 PASS, 0 FAIL) ✅ ·
  `make pre-merge-check` (PSP_LATRO_SKIP_CPPCHECK=1) ✅.

### Part 2 — texture data unchanged

- All 48 regenerated files are **byte-identical** to the previously committed
  ones (diffed every file against `git show HEAD:src/generated/…`).
- `tex_manifest.o` compiled from the new generated carrays is
  **byte-identical** to the one built from the committed carrays.
- Visual sweep: RENDER_TEST+FRAMEBUFFER_DUMP EBOOT built twice (HEAD with
  committed carrays vs this branch with generated carrays) and booted
  headless in PPSSPP v1.20.4 — the captured `frame_base.raw` menu frames are
  **byte-identical**. (The committed `menu_frame_120.raw` golden is from an
  older build `v0.14-49d17ad` and mismatches both equally — unrelated to this
  change.)
- Gates: `make dev` ✅ · `make -j8` ✅ · `make test` ✅ · `make pre-merge-check`
  ✅.

## Files

- `src/events_score.c` — god function split into 10 phase functions +
  dispatcher (Part 1).
- `Makefile` — `TEX_GEN_DIR` build-time generation, `-Ibuild`, order-only
  prereqs, `test` dep (Part 2).
- `scripts/check-tex-manifest.sh`, `tools/build_textures.py` — generated-dir
  parameterization.
- `tests/unit/test_sidebar_bake.c`,
  `tests/visual/test_card_render/{test_main.c,Makefile}` — build-dir includes.
- `src/generated/` — 48 files removed from git (regenerated at build time).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
