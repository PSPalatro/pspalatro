---
type: doc
status: done
area: project
tags: [chg, golden, harness, parallel, 2268]
---

# CHG-2268-sweep-parallel

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

Post-A, the 25-screen sweep is ~23 min of serial emulator boots. The blocker is
not the loop shape: every capture path runs `close-ppsspp.sh` (host-wide pkill
by process name) and the sweep refuses on any in-flight capture. Parallelism
needs per-worker isolation (own `--home` + runtime copy, PID-scoped kill or no
kill) and proof the flake-retry rate does not rise under contention.

## Approach

Workers own everything mutable: own `--home` (memstick), runtime installed
there per screen as today, per-screen logs/records (already name-keyed), one
warm render EBOOT shared read-only. The sweep fans its screen set across N
workers (default 4 of 8 cores, `--jobs` override); the attempt+retry verdict
logic moves into workers untouched. Pre-launch global kill is skipped inside
the sweep (workers opt out the same way QA sessions do); the sweep-start
foreign-capture guard stays — parallel-with-a-sibling is still refused, loudly.

## Tasks

- Prove 2-way concurrent captures work (distinct homes, no-kill) with no code changes
- Add GOLDEN_NO_KILL opt-out to the smoke pre-launch gate (mirror QA_CASE_NO_KILL)
- Fan sweep.sh across --jobs workers with per-worker homes; keep attempt/retry intact
- Prove flake parity: full serial vs full parallel verdicts identical on green tree
- Run gate, land, measure wall time

## Verification

- [x] 2-way concurrent captures pass unmodified (distinct homes, no-kill)
- [x] Full parallel sweep (4 workers): 24/25, 0 flakes, 415 s; stamp-race errors gone
- [x] booster_hand FAIL authenticated as upstream drift (#2285): serial control
  agrees byte-identically; diff localized to dealt faces; not re-recorded here
- [ ] `make test` + pre-merge gate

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

- The first parallel proof run (3 flakes + booster_hand FAIL) diagnosed, not
  assumed: flakes were a real build-system race (shared `$@.tmp` in the FORCE
  stamp recipes — fixed with per-PID tmp files for all four stamps), and the
  FAIL was authenticated upstream drift via serial control before any theory.
- Acceptance revised honestly: 25/25 is blocked by #2285 (not mine to
  re-record — baking it could launder a content bug). Flake parity (0 flakes)
  is the verdict judging this change.
- Serial remains the default (`--jobs 1`); parallel is opt-in until the
  sibling-session coexistence (BUSY refusal) gets a full-season test.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
