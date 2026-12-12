---
type: doc
status: done
area: project
tags: [chg, golden, harness, 2262]
---

# CHG-2262-golden-gate

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

`make golden-sweep` (25 screens) costs ~30 min wall clock per landing. Measured
this branch: one unity rebuild (`-DRENDER_TEST_SCREEN=N`, -j8) is **32.6 s** —
x25 screens ≈ 13.6 min of pure rebuilding — plus 25 serial emulator boots
(~56 s each ≈ 23 min; measured warm-stamp `settings:6`). Total ≈ 37 min.
The rebuild tax exists because `RENDER_TEST_SCREEN` is a compile-time `-D`
(Makefile:381-382) feeding a `#if` preset chain (src/main.c:665-1249), and the
#968 flag stamp rebuilds `src/main.o` on every screen switch. The remaining
~23 min is emulator boot + 200-frame run + compare, serial by design
(scripts/golden-sweep.sh loops; parallel captures kill each other — see Notes).

## Approach

Step 0 (measure), then A, then C. B demoted to last, only if still needed.

- **0. Instrument.** Per-screen seconds + sweep total in `scripts/golden-sweep.sh`
  (kept — genuinely useful observability, not scaffolding).
- **A. Build once.** Read the screen selector at boot from
  `ms0:/PSP/GAME/PSPalatroBGTest/render_screen.txt` (fixed dump-adjacent path,
  both game-dir ids tried — same dual-layout install the EBOOT already uses),
  defaulting to the compiled `RENDER_TEST_SCREEN` when absent. Convert the ~25
  `#if/#elif RENDER_TEST_SCREEN == N` preset arms plus the `> 0` tail and the
  three render-loop `#if`s (slots 8/12/18) to runtime `if/else` on one
  `render_screen` int. All arms are assignments and calls — runtime-safe.
  `tests/unit/test_render_slots.c` greps for the `#elif` spelling, so its
  `is_arm_for` moves to the `else if (render_screen == N)` spelling with the
  same bounded-number + before-the-loop rules. The `golden-test` loop stops
  passing `RENDER_TEST_SCREEN=$$n`; the smoke script writes the config file per
  screen instead. `RENDER_TEST_DUMP_FRAME(S)` stay compile-time (no swept
  screen varies them today).
- **C. `make golden-fast`.** Compute the must-run set from
  `diff ∩ golden.json sources` (all 25 populated; checks 6/8 already compute
  this shape). **Shared-infra deny-list → full sweep, no scoping**
  (`src/graphics.c`, `src/ui/ui.c`, `src/ui/ui_common.c`, `src/draw_core.c` —
  the map deliberately omits them, and #2247 proved a ui.c change needs all 25).
  Core set (menu/ingame/shop/blinds/cashout) always runs as the blind-spot net.

## Tasks

- Add per-screen + total seconds to scripts/golden-sweep.sh
- Measure the split: time one RENDER_TEST_SCREEN rebuild vs one warm-stamp screen
- Convert main.c preset chain to runtime render_screen (file, default = macro)
- Update test_render_slots.c arm spelling (keep bounded-number + pre-loop rules)
- golden-test loop: write render_screen.txt per screen, drop per-screen -D
- Prove A: full sweep 25/25 AFTER (every screen pixel-matching its golden proves
  mapping correctness; arm presence per slot proved by test_render_slots)
- Implement golden-fast with shared-infra deny-list
- Land A standalone first, then C as a second commit

## Verification

- [x] Build passes — `make -j8 EBOOT.PBP` clean (normal + RENDER_TEST variants)
- [x] Tests pass — `make test` rc=0 (85/85; test_render_slots 8/8 on the new spelling)
- [x] A-proof full sweep 25/25 AFTER, 0 main.o recompiles, 1381 s total (was ~37 min)
- [x] `make golden-fast` on this branch: core 5/5 in 304 s; deny path verified
  (src/ui/ui.c range → FULL); join verified (shop.c fans to shop-derived screens)

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal; golden.json sources map and fixture checks untouched
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- **B (parallelize) demoted.** `golden-sweep.sh:10-15` + `close-ppsspp.sh`: every
  capture path kills ALL PPSSPP processes by name, and the sweep refuses (exit 2)
  if any capture is in flight. Parallelism needs per-worker emulator isolation
  or scoped kill — real work with a real lying-capture risk. Revisit only if A+C
  leave the gate above target.
- The 25/25 was never a repo gate (not in pre-merge-check.sh or CI) — it was the
  #2247 plan's acceptance line. C does not remove a gate; it scopes an already
  manual one, with the deny-list as the backstop.
- `RENDER_TEST_SCREEN` keeps its `#ifndef` default (menu) so direct builds
  without the config file behave exactly as today.
- **Shop-scare postmortem (read this before blaming pixels).** `shop:3` failed at
  5428 px three times running — new file path, retry, AND the old `-D` mechanism
  (byte-identical numbers, which exonerated the conversion but indicted the
  tree). The full after-sweep then passed shop at **0 px**. The difference:
  `sweep.sh attempt()` does `rm -rf build/golden-home` per screen; my direct
  `make golden-test` runs reused one HOME and accumulated state that shifts shop
  pixels deterministically. This is the documented trap at sweep.sh:113-116
  ("the last screen is where that shows up as a bogus capture failure") — I
  walked into it while measuring. Corollary: the b2cad9b4-drift suspicion
  recorded earlier is RETRACTED — shop's Oct-10 golden is fine on current main.
  And: consecutive direct golden-test runs are not evidence of anything; the
  sweep's fresh-HOME discipline is load-bearing, and Step C must keep it.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
