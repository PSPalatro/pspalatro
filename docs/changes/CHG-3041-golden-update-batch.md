---
type: doc
status: done
area: tooling
tags: [golden, batch, tooling, 3041]
---

# CHG-3041-golden-update-batch

Issue: https://github.com/scotthawes/PSP-latro/issues/3041

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

`#2596` added one-boot batch capture to `golden-sweep`, but `golden-update` and
`golden-record` still booted PPSSPP once per screen for recording and again per
screen for verification. A deliberate 25-screen refresh therefore ran 50 boots.

## Approach

- `scripts/golden-update.sh`: when more than one screen is requested and batch
  is enabled, build the batch-capable EBOOT once, capture every requested screen
  in one boot (`--batch-screens` / `--batch-out`), and write each frame into its
  anchor through the harness's existing no-boot `--captured ... --update-golden`
  writer so preview PNG and `golden.json` provenance stay in sync in one place.
- Unless `--no-verify`, a second one-boot batch capture feeds per-screen
  `--captured` comparisons. A passed screen keeps the committed preview when the
  raw frame is byte-identical; a rejected screen restores only its own raw/png
  and its `golden.json` entry. A batch capture failure on either pass restores
  the pre-batch anchors and falls back to the existing per-screen lane, so a
  harness error is never reported as a verdict.
- Added `--no-batch` (mirroring `golden-sweep`) and `--print-only` reports the
  chosen capture lane; `--help` and the golden README document the default.
- `tests/unit/check_golden_update_batch.sh` (+ `checks/golden-update-batch.mk`):
  fixture repo and stub harness covering batch record + verify, per-screen
  restore on rejection, `--no-verify`, record/verify fallback, `--no-batch`,
  `--print-only` lane reporting and usage/help.

## Tasks

- [x] Write the plan and failing selftest first.
- [x] Implement the batch lane in `scripts/golden-update.sh`.
- [x] Wire the new check fragment and update the golden README / Makefile comment.
- [x] Add CHG record and run gates.

## Verification

- [x] `bash tests/unit/check_golden_update_batch.sh` (41 cases)
- [x] `bash tests/unit/check_golden_update_args.sh`
- [x] Scoped real emulator run: `make golden-update GOLDEN_UPDATE_ARGS='--screens "menu:0 shop:3"'`
      recorded 2/2 and verified 2/2 through the batch lane (fixture tree reset afterwards)
- [x] `python3 scripts/check-doc-index.py`, `check-context.sh`,
      `check-docs-portable.py`, `check-chg-record.sh origin/main`
- [x] `bash scripts/gates/edit-gate.sh --base origin/main`, `make landing-gate`

## Context sync

- [x] Yes — `tests/integration/golden/README.md` regenerating section and
      `Makefile` golden-update comment; `--help`/usage in the script.

## See Also

- [[docs/README|Documentation Map]]
- [[docs/plans/3041-golden-update-batch|Plan: #3041]]
- [[HOME|Back to Home]]
