# CHG-1930-reachability-baseline-progress
type: doc
status: done
area: project
tags: [template]
---

# CHG-1930-reachability-baseline-progress

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-29 |
| Last updated | 2026-09-29 |
| Owner | build agent |

## Context

`tests/unit/reachability-baseline.txt` names the `src/` modules no host test
can reach, and `scripts/check-test-reachability.py` fails when that set **grows**
(#1288). A module that becomes reachable is progress, and the check reports it as
removable rather than rewriting the file itself.

The baseline had drifted: four modules became reachable and the file was never
regenerated, so a gate that reports its own progress was leaving stale entries in
place. Nothing was red — the check passed while naming four entries as removable.

## Approach

Run the regeneration the check itself points at, and prove the update did not
cost the gate its teeth.

`python3 scripts/check-test-reachability.py --update` rewrites the file from the
current tree. It is data only: no checker logic changes, so the risk is not
"does the rule still work" but "did the file become a rubber stamp".

## Tasks

- [x] Confirm the four stale entries the check reported
- [x] Run `--update`
- [x] Verify the diff is exactly those four removals
- [x] **Negative control** — make a reachable module unreachable and confirm the
      gate still fails
- [ ] `make pre-merge-check`

## Verification

- [x] `python3 scripts/check-test-reachability.py` before — reports `4 gained`,
      exits 0
- [x] `--update` — `baseline written: tests/unit/reachability-baseline.txt (29 modules)`
- [x] `git diff` — 4 deletions, 0 insertions, no other file touched
- [x] `python3 scripts/check-test-reachability.py` after — `no module lost reachability`,
      exit 0, and the "progress" report is gone
- [x] Negative control: removed `../../src/screen/runinfo.c` from the
      `$(CHROME_TARGET)` roots at `tests/unit/Makefile:183` →
      `❌ reachability dropped for 1 module(s)`, exit 1. Reverted.
- [ ] `make test`
- [ ] `make pre-merge-check`

## Context sync

- [x] Yes — updated:
  - [x] `tests/unit/reachability-baseline.txt` (the 4 removable entries, removed)
  - [ ] `docs/project/CONTEXT.md` (no key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (no skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (no build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (no layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

**The first two controls were wrong, and saying so is the point.**

A control that passes proves nothing about the thing it was meant to test, so
both were discarded rather than reported as evidence:

1. Renaming `src/screen/pause.c` in the Makefile to `pause.c.disabled` did **not**
   remove it from the graph — it only removed a *name*. The check reported "1
   gained", which looked like a pass and was actually a different assertion.
2. Replacing `../../src/screen/runinfo.c` in the Makefile hit **line 70, a
   comment**, not the `$(CHROME_TARGET)` dependency on line 183 that actually
   names it. The gate stayed green, and a naive reading would have concluded the
   check no longer bites.

Only the third attempt — editing the dependency line — produced the real
negative: `❌ reachability dropped for 1 module(s)`, exit 1. That is what makes
the green state on this branch mean something. A baseline that had been quietly
weakened would have looked identical to a correct one for as long as nobody broke
an include chain.

**`main` moved to `2373cdbb` before this branch was cut**, so the four stale
entries were re-confirmed against current `main` rather than an earlier reading.

**This is progress in the coverage picture** (#1930), not a change to the
measurement itself. The four modules are now provably reachable from a host
suite; the baseline records 29 still-unreachable modules, of which the six in
`src/hal` and `main.c` are expected — they need the PSP SDK.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
