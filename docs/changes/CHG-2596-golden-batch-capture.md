---
type: doc
status: done
area: tooling
tags: [golden, capture, 2596]
---

# CHG-2596-golden-batch-capture

Issue: https://github.com/scotthawes/PSP-latro/issues/2596

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

A golden screen costs ~55s per boot, because every screen gets its own PPSSPP
boot. #2596 proposed one boot rendering N named screens, with byte-identity to
the single-boot captures as the acceptance bar, and required the `golden-sweep`
per-screen report to stay unchanged.

## Approach

- **`src/main.c` (RENDER_TEST + FRAMEBUFFER_DUMP builds):** an optional
  `render_batch.txt` (whitespace/line-separated slot ids) selects batch capture.
  After boot, once, the EBOOT frees the decoded music contexts (frees heap for the
  snapshot; audio has no pixel effect in capture) and snapshots the application
  `.data` prefix (`_fdata`..`&sce_newlib_heap_kb_size`, deliberately excluding
  newlib's heap/stdio state) and all `.bss` (`__bss_start`..`_end`). For each
  slot it restores the snapshot, reseeds the util RNG with the capture seed,
  applies the existing per-screen preset, runs the 200-frame loop, and writes
  `frame_batch_<slot>.raw`; the last screen also writes `frame_base.raw` so the
  existing harness wake-up is unchanged. No batch file means the old single-screen
  path runs unchanged.
- **`tests/integration/ppsspp_headless_smoke.sh`:** added `--batch-screens
  "name:slot ..." --batch-out DIR` for the one-boot capture, and `--captured
  FILE` to compare an already-captured frame through the existing provenance,
  `compare_frames.py` and verdict path without booting.
- **`scripts/golden-sweep.sh`:** the serial lane now defaults to one batch capture
  for a multi-screen scope, compares each captured frame through `--captured`,
  and falls back to the ordinary single-screen retry path for any screen that
  fails. `--no-batch` restores the historical per-screen lane; `--jobs N` keeps
  the parallel per-screen lane. Arg/scope reporting is unchanged.
- **Golden README** documents the batch default and `--no-batch`.

## Tasks

- [x] One-boot batch capture in the RENDER_TEST EBOOT with application+BSS
      snapshot restore between screens.
- [x] Harness batch-capture and compare-only modes.
- [x] `golden-sweep` serial default batch lane + retry fallback + `--no-batch`.
- [x] Scope selftest accepts `--no-batch`.
- [x] Byte-identity checked for `blinds`, `ingame`, `shop` against the freshly
      refreshed single-boot goldens.

## Verification

- [x] Batch capture vs single-boot goldens (`sha256` prefix and byte comparison):
  - `blinds`: `99be4c05f5366861` — **byte-identical** (0 differing bytes)
  - `ingame`: `b98747c0755c88ea...` — **byte-identical** (0 differing bytes)
  - `shop`: `165941baf6019d5a...` — **byte-identical** (0 differing bytes)
- [x] `make golden-sweep GOLDEN_SWEEP_ARGS='--screens "blinds:1 ingame:2 shop:3"'`
      -> `PASS` x3, `screens: 3 matched of 3 · 0 failing · 0 flaking (retry
      differed) · 0 could not run · 33s total` (was ~55s per screen).
- [x] `ppsspp_headless_smoke.sh --captured` comparisons: 3/3 `GOLDEN PASS` with
      per-screen `compare_<screen>.json` records.
- [x] `bash tests/unit/check_golden_sweep_scope.sh`: 5 passed, 0 failed.
- [x] `make golden-sweep GOLDEN_SWEEP_ARGS='--screens "blinds:1"'` (single-screen
      lane) passes.
- [x] `python3 tests/unit/check_golden_fixtures.py` and doc/context checks.
- [x] `make edit-gate --base origin/main` and `make landing-gate` (default pixels).

## Context sync

- [x] Yes — `tests/integration/golden/README.md` updated for the batch default and
      `--no-batch`; `scripts/golden-sweep.sh` usage updated.

## Notes

The snapshot restore covers the application's initialised data and all BSS; the
newlib heap/stdio region is deliberately excluded from the restore so heap
metadata and FILE state stay consistent across screens. The batch capture is
only taken when `render_batch.txt` exists and names more than one slot.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
