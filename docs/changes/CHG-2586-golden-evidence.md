---
type: doc
status: done
area: project
tags: [goldens, harness, diagnostics]
---

# CHG-2586-golden-evidence

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-23 |
| Last updated | 2026-10-23 |
| Owner | build agent |

## Context

A failed golden comparison keeps `compare_<screen>.json` and `ppsspp.log`, and
loses the captured frame. The frame is written into the PPSSPP home the run used;
`golden-sweep` deletes that home before each attempt (`scripts/golden-sweep.sh:137`)
and `ppsspp_headless_smoke.sh` never copies the frame into its `--workdir`. After a
sweep the verdict survives and the picture does not.

The JSON says `pixels_over_tolerance: 969`; it does not say *where*. Telling "a
rendering regression" from "the version label" is exactly a question about where,
so the only recourse is to boot the emulator again and diff the raws by hand.

Measured cost while verifying #2574: one extra boot to locate a 3.18 % mismatch
(the answer was a 6x3 px patch), four more to establish that the render is
deterministic, and #2585 left unanswerable because the frame and binary that
produced the one passing capture no longer exist.

## Approach

- Extract the inline comparison from `ppsspp_headless_smoke.sh` into
  `tests/integration/golden/compare_frames.py`. That is the seam: bbox arithmetic
  becomes testable against synthetic frames, with no emulator in the loop.
- Add a `bbox` (x, y, w, h, count) of the pixels **over tolerance** to the verdict
  JSON. Empty on a pass.
- On mismatch or could-not-audit, copy the captured `.raw` beside the verdict as
  `<screen>_captured.raw` and print the path, as the passing path already does.
- Nothing about a passing run's printed output changes: the three tiers compare
  runs by eye, and a cosmetic diff there would read as a behaviour change.

## Tasks

- [x] `docs/plans/2586-golden-evidence.md` — plan first, indexed
- [x] `tests/unit/checks/golden-compare.mk` + `check_golden_compare.sh` — red first
- [x] `tests/integration/golden/compare_frames.py` — comparison + bbox, exit 0/1/2
- [x] `ppsspp_headless_smoke.sh` — call the module; retain the frame on failure
- [x] guard the call: `set -e` was aborting the script at the comparison, making every
      line after it — the mismatch message, the could-not-audit split, the retention —
      unreachable. Pre-existing, exposed by putting a line after the comparison.

## Found on the way

The `GOLDEN MISMATCH` branch in `ppsspp_headless_smoke.sh` had **never run**. The
script sets `set -euo pipefail` and called the comparison bare, so a non-zero status
from the comparator exited the script at that line. The first real mismatch
therefore produced a JSON verdict and an exit code, and nothing else. The retention
is what made it visible: a line that should have printed, did not.

## Verification

- [ ] Build passes (`make clean && make`)
- [ ] Tests pass (`make test`)
- [ ] Visual verification (if UI change)

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
