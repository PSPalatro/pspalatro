---
type: change
status: archived
area: project
tags: [chg, frame,budget]
created: |
---

# CHG-1480-frame-budget

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |

## Context

#1480 asked for the gameplay worst frame to be measured and attributed between CPU and
GE, so that "does one more animated primitive fit in 16.68 ms" would stop being a
guess. The 2026-08 profile ranks hotspots at `-O0` with no draw-side accounting, and
`docs/performance_baseline.md` measures boot while telling the reader to profile
gameplay. Nothing in the docs gave a per-frame number for scoring, cashout, shop or a
booster open.

The pass found the per-frame instrument was wrong, fixed it, and established what this
host can and cannot answer. The measurement record is
`docs/performance_gameplay_2026-09.md`.

## What landed

- **`game_debug_tick_mark()` billed the wrong bank.** `src/main.c` marks each phase at
  its *end*, and the function credited the elapsed leg to the phase marked one call
  earlier (`g_dbgtick_last_phase`), so every bank was shifted by one leg and DRAW — the
  frame's last phase — was never billed. Measured on a release QA run: `draw_us = 0` on
  **1831 of 1831** `frame_end` lines, with `update_us` median 31,599 µs carrying the
  draw work. A mark now bills the phase it names, and the dead `g_dbgtick_last_phase`
  state is gone.
- **The phase constants moved to `src/externs.h`** and the accounting lost its
  `#ifndef HOST_TEST` guard: it is pure counter arithmetic, and the PSP-only guard is
  exactly what made the defect untestable. `game_debug_tick_phase_ticks(phase)` exposes
  the banks so a host suite can assert them.
- **Host coverage with teeth**: `test_shake.c` case (f) drives the four legs with a fake
  clock (a strong `hal_rtc_get_tick` over the weak stub) and asserts 300 / 50 / 900 /
  250 µs. Verified by re-planting the old billing (every leg credited to UPDATE): the
  case aborts at the AUDIO assertion, rc 134.
- **`docs/performance_gameplay_2026-09.md`** — method (QA-input build, scripted flow,
  headless run, `frame_end` log), the before/after attribution table, the environment
  limits, the blocked/GE-share derivation, and the answer to #1480's fourth item.
- **`docs/performance_baseline.md`** now points its "Profile gameplay, not boot"
  recommendation at that record instead of leaving the reader with boot numbers.

## What this pass does NOT claim

- **No absolute PSP frame budget.** The repo's only headless route runs PPSSPP
  (`--headless --graphics=software` in `tests/integration/ppsspp_headless_smoke.sh`),
  i.e. the host rasterises; the QA guest also runs unthrottled (the log's own `fps`
  reads 322–1050 on early frames). Emulator microseconds are host-bound and fill
  rate — the binding constraint for animation on a 333 MHz PSP — is invisible there.
  Publishing a "worst frame ms" from this box would be a fabricated number.
- **What is usable instead**: the *relative* per-frame CPU split of one build on one
  host, which is what a before/after regression check needs. The hardware recipe is in
  the record: the same EBOOT already logs the split, so a PSP run with the same
  `qa_script.txt` yields the PSP numbers.

## Verification

- [x] Pre-fix measurement: 1831 `frame_end` lines, `draw_us = 0` on every one,
  `update_us` median 31,599 µs of `total_us` median 31,678 µs (release QA build,
  headless PPSSPP, 80 s window)
- [x] Post-fix measurement, same method: **2929 of 2929** lines with `draw_us > 0`
  (median 1,795 µs, max 43,131 µs), `update_us` median 27 µs — the mis-billed time
  moved to the bank that earned it
- [x] `test_shake.c` (f) passes with the exact legs; re-planting the old billing aborts
  it at rc 134
- [x] Full host suite passes
- [ ] Pre-merge gate passes

## Context sync

- [x] `docs/performance_baseline.md` (boot figures, now pointing at the gameplay
  record), `docs/performance_profile_2026-08.md` (unchanged — it is evidence at a
  revision), `docs/animation-requirements.md` §6 (quoted for the item-4 answer)

## Notes

- **`src/main.c` was not touched.** The alternate single-phase builds reach the same
  mis-billing through `PHASE_RUN_LOOP`'s trailing `game_debug_tick_mark(DBG_PHASE_DRAW)`
  (`src/main.c:515`) — that call is now correct too, because the fix is inside `mark()`.
  No main.c edit was needed, so the approval gate was not engaged.
- **Driving the burst reproducibly is the next step for the flow work.** This pass ran
  the driver end-to-end (the guest reached a scoring-capable state in the earlier run
  via the input path #1477 documented), but the committed artifact is the *record*, not
  a `.case` file: no script here has been shown to reach and hold a scoring burst, and
  committing one untested would be the same overstatement this record exists to avoid.
- **`DBG_PHASE_IDLE` is still never billed**, deliberately: the flip leg is
  frame-relative and outside the drawn frame. The record documents how to recover the
  blocked share from the log's own timestamps.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
