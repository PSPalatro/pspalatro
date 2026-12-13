---
type: doc
status: done
area: project
tags: [goldens, harness, agents, concurrency]
---

# CHG-2580-golden-capture-lock

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-23 |
| Last updated | 2026-10-23 |
| Owner | build agent |

## Context

Verifying the pixel half of `make landing-gate` on a machine with other sessions
running produced a false red:

```
golden provenance OK [menu]: sha256 a7c6284d1dab... matches golden.json
  capture attempt 1 failed (the emulator exited before the frame dump was produced) — retrying
{"within_tolerance": false, "pixels_over_tolerance": 4154,
 "pixel_ratio_over_tolerance": 0.031817, "max_channel_diff_any_pixel": 252}
```

Same tree, same screen, minutes later:

```
{"within_tolerance": true, "pixels_over_tolerance": 7, "pixel_ratio_over_tolerance": 5.4e-05}
GOLDEN PASS [menu]
```

Locating the residual seven pixels gave `x=424..429 y=3..5` — glyph-scale, inside
the 40x headroom this repo's own golden README records for the version label. So
the frame was fine and the 3.18% was not a rendering statement at all.

Two defects produced it:

1. **The cheap command took no lock.** The harness kills PPSSPP host-wide, and
   `golden-sweep` refused on a pgrep scan, but `golden-test`, `golden-update` and
   direct calls to `ppsspp_headless_smoke.sh` captured unlocked. A sibling
   session's run killed attempt 1.
2. **A restart was compared as evidence.** The retry's frame went through the
   normal comparison, so "the picture is wrong" and "we never got a clean
   picture" shared one verdict.


<!-- Why does this change need to happen? What problem does it solve? -->

## Approach

- **One lock, `mkdir` as the primitive.** `scripts/lib/golden-lock.sh`; the lock
  directory carries pid, cwd, label and start time, so a refusal names the session
  to wait for. A lock whose pid is gone is reclaimed rather than blocking the
  machine until someone notices. `ppsspp_headless_smoke.sh` acquires it (which
  covers `golden-test` and `golden-update`); `golden-sweep` holds it for the whole
  sweep and exports `PSP_LATRO_GOLDEN_LOCK_HELD=1` so its parallel workers (#2268)
  inherit it instead of serialising on it.
- **A verdict function, not an inline ternary.** `golden_verdict_exit` maps
  (compare rc, restarted) to an exit code: 0 match, 1 clean mismatch, **2 mismatch
  after a dead attempt**, 2 when the comparison could not run. It is a pure
  function so it is testable without an emulator — the point being that a rule
  provable only by racing two emulators is a rule nobody tests.
- The capture section tracks `CAPTURE_RESTARTED` when an attempt dies, which is the
  only input the rule needs.

Trade-off: a mismatch that follows a transient capture failure now costs a re-run
instead of reporting a regression. That is the correct direction — a false red on
a rendering gate teaches people to ignore the gate, which is the failure this issue
is about.

## Tasks

- [x] `scripts/lib/golden-lock.sh` — lock + `golden_verdict_exit`
- [x] `ppsspp_headless_smoke.sh` — acquire before capture; track a restarted attempt; use the rule
- [x] `scripts/golden-sweep.sh` — hold the lock for the whole sweep, workers inherit
- [x] `tests/unit/checks/golden-capture.mk` + `check_golden_capture.sh` — 10 cases, no emulator
- [x] `tests/integration/golden/README.md` — the lock, and what a restart means

## Verification

- [x] `check-golden-capture` — 10/10: lock taken, release removes it, second capture
      refuses with exit 2, refusal names holder cwd and label, refusal says nothing
      was judged, stale lock reclaimed, verdict table `0 0 1 2 2`, and all three
      call sites wired
- [x] End-to-end refusal: a live lock holder made a real harness run print
      `BUSY … holder: pid 48932 in <local>/PSP-latro-SOMEONE-ELSE` and exit **2**
      without booting the emulator
- [x] `check-golden-capture` is discovered by `gen_check_targets.sh --phase` (66 checks)
- [x] A clean `menu` capture on this tree passes at 7 px over tolerance, matching the
      16 px this repo's golden README records for the version label
- [x] `docs/` corpus check passes (143 documents)
- [x] Build passes (`make EBOOT.PBP RENDER_TEST=1 FRAMEBUFFER_DUMP=1`)
- [x] Visual verification — the clean capture above

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed (the golden README is the
      harness's own document, updated above)
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

`title` is still unverified for this tree: two sweep attempts were refused (`BUSY`)
because other sessions were capturing, which is the guard working. The README
records title as the worst case for version-label drift (188 px, 3.5x headroom), so
a clean run is worth having before a release, not before landing this change.

This is the third instance in one session of the same shape — a check that cannot
distinguish "nothing was judged" from "something failed" (`check-phase` had no
timeout, `pre-merge-check` was retired for cost, and now this). Worth watching as a
pattern rather than fixing one at a time.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
