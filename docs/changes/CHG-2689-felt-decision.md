---
type: doc
status: done
area: graphics
tags: [background, felt, decision]
---

# CHG-2689-felt-decision

Issue: https://github.com/scotthawes/psp-latro/issues/2689

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

The gameplay felt (`draw_felt_flow()`) warps a 24×14 UV mesh with a sine of
screen coordinates. Like the splash's polar mapping (#2688), sine is non-affine
and could in principle crease at cell boundaries. The issue recorded the
mechanism but also the evidence gap: no banding has been reported on the felt,
subtle contrast makes it less visible, and PPSSPP's software renderer did not
reproduce the splash's banding, so a capture decision is hardware-only.

## Decision

**Leave the current sine warp as is; record why and revisit only on evidence.**

- The warp is what makes the baked felt paint read as a moving surface rather
  than a sliding image; a rigid pan was already rejected in review
  (`docs/background-felt-plasma-trials.md`).
- The cheapest exact option (affine translation only) reopens that rejected
  look; convergence (more vertices) and baked frame sequences have unmeasured
  CPU/memory costs on the 333 MHz budget.
- No artefact has been reported or reproduced; changing shipping rendering
  speculatively would invalidate the frozen baseline work without a measured
  benefit.
- If a hardware capture shows visible cell creases, reopen with that capture
  and evaluate convergence vs. the rejected rigid pan.

## Approach

- Record the decision in `docs/background-felt-plasma-trials.md`'s open
  questions section (the hardware-capture question becomes a revisit trigger).

## Tasks

- [x] Decision recorded with rationale and revisit trigger.
- [x] No rendering code or golden change.

## Verification

- [x] `python3 scripts/check-doc-index.py`, `bash scripts/check-context.sh`,
      `python3 scripts/check-docs-portable.py`, `bash scripts/check-chg-record.sh`
- [x] `make edit-gate` and landing gate (`--no-pixels`) before handoff.

## Context sync

- [x] `docs/background-felt-plasma-trials.md` updated; no code/spec ownership change.

## Notes

This closes the open design question; it does not claim the sine interpolation
is mathematically linear. A hardware observation is the trigger to revisit.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
