---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2411-pinned-expectation-drift

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-18 |
| Last updated | 2026-10-18 |
| Owner | build agent |

## Context

The systemic class: a gate that pins a **scalar** count and must be hand-edited
whenever unrelated work moves it. Measured live in `tests/unit/check_chg_section_selftest.sh`
case 7, which pinned `EXPECTED_EMPTY_ON_MAIN=28` — the number of empty required
sections across every `docs/changes/CHG-*.md` on `main`.

A scalar pin fails in **both** directions and cannot tell them apart:

- the count goes **up** — a record shipped with an empty required section (the real
  tripwire this case exists for);
- the count goes **down** — a record was filled in, which is the *good* outcome.

Both print the same "expected 28, got N" message, so the good case reads exactly
like a defect. Across recent waves the pin moved `25 → 28 → 31 → 28`, and each move
cost a manual edit that looked like a bug being papered over. The cppcheck baseline
(#2385) is the same class, already fixed by classifying drift instead of pinning a
raw expectation.

## Approach

Replace the scalar pin with the **membership / shrink-only** model this repo already
uses for `tests/unit/reachability-baseline.txt` and
`tests/unit/citation-drift-baseline.txt`:

- `tests/unit/chg-empty-sections-baseline.txt` lists each empty (record, section)
  pair as a stable `<record> :: <section>` row. It is committed and can only
  shrink.
- Case 7 sweeps the live empty set with the **same** extraction pipeline
  (`section_is_empty`, unchanged since #2018) and compares it to the baseline:
  - a live pair **not** in the baseline → a record shipped empty; the failure names
    the record **and** the section (the tripwire);
  - a baseline pair that is **no longer** empty → stale debt; the failure names that
    row (the debt-cleared direction, same convention as reachability/citation);
  - equal → PASS.
- A named one-command refresh regenerates the baseline from the live tree:
  `make -C tests/unit check-chg-section-selftest-update` (equivalently
  `bash tests/unit/check_chg_section_selftest.sh --update`). Every failure message
  points at it. It runs the sweep+write only — a fast path that skips the
  throwaway-repo cases.

Cases 1–6 and the extraction pipeline are unchanged; only case 7 (and the new
fixture cases 7a/7b) drive the baseline logic.

## Tasks

- [x] Add `tests/unit/chg-empty-sections-baseline.txt` with the 28 empty
      (record, section) pairs as stable rows.
- [x] Rewrite case 7 to compare the live empty set against the baseline.
- [x] Prove both directions in-tree: case 7a (a new empty section fails and is
      named) and case 7b (a cleared baselined section fails on that row, not as a
      count mismatch).
- [x] Add the `--update` fast path and the `check-chg-section-selftest-update`
      Make target; name it in every failure message.
- [x] Keep `section_is_empty` and cases 1–6 unchanged.
- [x] Record the three baseline models (classifier / membership / scalar) in the
      selftest header and `docs/project/WORKFLOWS.md`.

## Verification

- [x] Real selftest green: `make -C tests/unit check-chg-section-selftest` → all
      cases pass, `28 empty section(s) on main match the baseline of 28`.
- [x] New-empty direction: case 7a seeds a synthetic empty `## Approach` not in the
      baseline, and the comparison fails naming
      `CHG-9999-empty-probe.md :: Approach`.
- [x] Filled direction: case 7b fills a baselined section in a temp copy; the check
      fails **only** on the stale row and does not emit a numeric count mismatch.
- [x] Refresh is idempotent: `--update` twice yields a byte-identical baseline.
- [x] `make -C tests/unit check-test-targets` green (new target wired into `.PHONY`).
- [x] `make -C tests/unit run` green.
- [x] Docs: `make check-docs` green.
- [x] Change record: `bash scripts/check-chg-record.sh` passes.
- [ ] Build passes (`make clean && make`) — **not run**: host has no PSP SDK; the
      change touches only `tests/` and one docs page, and the host suite is the
      relevant surface.
- [x] Visual verification: not applicable — no UI or runtime change.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [x] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- Why a SET and not a number: a set carries identity, so a disagreement names the
  row and therefore the action. A scalar carries only magnitude, and magnitude
  cannot distinguish progress from regression — that is the whole defect.
- The baseline deliberately records known-empty sections rather than failing the
  gate on them: the shipped gate is branch-local, so those records only bite when a
  branch touches one, which is the correct moment to demand it be filled.
- Refresh is for the reviewed, intended case (or clearing rows after filling a
  record); filling the record is the normal fix.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
