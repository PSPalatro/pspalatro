---
type: doc
status: done
area: tooling
tags: [plan, golden, batch, 3041]
---

# Plan: #3041 — batch golden-update capture

**Current** — implemented for #3041; once landed it is the record of the decision.
**Issue:** [#3041](https://github.com/scotthawes/PSP-latro/issues/3041)

## Goal

Reuse the one-boot batch capture path added for `golden-sweep` in #2596 inside
`scripts/golden-update.sh`, so a deliberate refresh records every requested
screen in one boot and verifies them in one more boot instead of two boots per
screen.

## Changes

1. **Batch record pass** — when more than one screen is requested and batch is
   enabled (`--no-batch` opts out), build the batch-capable EBOOT once and run
   the harness `--batch-screens` / `--batch-out` once for the whole set. Each
   captured frame is written into its anchor through the harness's existing
   `--captured ... --update-golden` branch (no boot), which keeps the preview
   PNG and `golden.json` provenance sync in one place.
2. **Batch verify pass** — unless `--no-verify`, a second one-boot batch capture
   feeds `--captured` comparisons for every screen. Per-screen outcomes stay the
   existing ones: a byte-identical frame keeps the previously committed preview;
   a disagreement restores that screen's raw/png and its `golden.json` entry
   only, and counts as rejected. A batch capture failure on either pass restores
   anything already written and falls back to the existing per-screen lane, so a
   harness error is never reported as a verdict.
3. **Lane control** — add `--no-batch` (mirroring `golden-sweep`) and have
   `--print-only` report the chosen capture lane. Update the golden README.
4. **Tests** — extend the golden-update unit checks with a synthetic repo and a
   stub harness covering: batch record + verify uses one boot per pass and a
   no-boot writer per screen; rejection restores only the affected screen;
   `--no-verify` skips the verify boot; a failing batch falls back per screen;
   `--no-batch` and `--print-only` report the lane; `--help` names batch.

## Seams under test

- `scripts/golden-update.sh` CLI (`--print-only`, `--no-batch`, `--no-verify`,
  `--screens`) and its calls to `make` / `tests/integration/ppsspp_headless_smoke.sh`
  in a throwaway fixture with stubbed binaries (no emulator, no licensed runtime).

## Verification

- `bash tests/unit/check_golden_update_args.sh` and the new batch selftest
- `make edit-gate --base origin/main`, `make landing-gate`
- doc checks (`check-doc-index.py`, `check-context.sh`, `check-docs-portable.py`,
  `check-chg-record.sh origin/main`)
