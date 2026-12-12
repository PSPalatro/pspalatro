---
type: change
status: done
area: project
tags: [chg, docs, roadmap, generated, 2123, 2103, 2113]
created: |
---

# CHG-2123-roadmap-closed-counts

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

`docs/roadmaps/v1.6.md` claimed v1.5 "closed 35/35 of its issues; the board is
green", over a `v1.5.md` whose own story table holds **34** rows and whose own
header says 34/34. `docs/STATUS.md` cites both roadmaps as evidence of
completeness and had 34/34 right — so a reader opening the roadmap got a
different completeness claim from a reader opening the status page, and the
larger of the two.

Unlike #2103/#2116, this was wrong **when written**, not stale: the neighbouring
sentence calls v1.6 a continuation, so the 35 looks like a v1.6 story counted
into a v1.5 total.

The spot-check the issue also asked for found a second error of a different kind:
`STATUS.md` and `v1.6.md` both said v1.6 was "16/17 closed", but **v1.6's table
holds 24 stories**, not 17.

## Approach

`scripts/check_roadmap_closed_counts.py` derives the **denominator** from each
story table and fails when a stated total disagrees — including a claim one
roadmap makes about *another* roadmap, which is the shape this defect had and the
shape a self-only check would miss.

**The numerator is not checked, and the script says so.** How many issues are
closed lives on GitHub, not in the table. A checker that cannot see it must not
imply that it has; it reports the numerator as stated and prints that closure
needs `gh`. The figures below were verified against GitHub when this was
written.

Measured, not assumed: **v1.5 = 34 ids, all CLOSED → 34/34.** **v1.6 = 24 ids,
23 CLOSED, the exception #1063 → 23/24.**

Three false positives the control caught, all in the checker:

- `8888/4444` from a version line, and every `n / m` ratio in the prose, read as
  closed-count claims. Filtered on a plausible denominator.
- A fraction whose numerator exceeds its denominator (`23/17`) was being
  *silently dropped* by that same filter — so a typo would have gone unremarked.
  It is now reported as malformed.
- `v1.6` occurs inside `ORIENTATION-v1.6.md` throughout the file, so matching the
  label as a bare substring made every sentence look like a claim about v1.6.
  Attribution now requires the label to stand alone, not inside a path.

## Tasks

- [x] Correct `v1.6.md`'s v1.5 claim to 34 rows, verified against GitHub
- [x] Correct `v1.6.md`'s own figure to 23/24, verified against GitHub
- [x] Correct `STATUS.md`'s v1.6 figure to 23/24
- [x] `scripts/check_roadmap_closed_counts.py` — `--json`, cross-document aware
- [x] `tests/unit/check_roadmap_counts_selftest.py` — 6 checks, 4 mutations
- [x] Wire `check-roadmap-counts` into `make run`

## Verification

`make -C tests/unit check-roadmap-counts` → **rc 0**.

Control, mutating a roadmap and never the checker — **6 checks, 6 passed**:

| arm | mutation | required | got |
|---|---|---|---|
| positive | the corrected roadmaps | passes | rc 0 |
| M1 | v1.6 claims v1.5 35/35 (the filed defect) | fails | rc≠0, names v1.5.md's 34 rows |
| M2 | v1.5 contradicts its own table | fails | rc≠0 |
| M3 | v1.6 states a malformed 23/17 | fails | rc≠0, reported as not a completed fraction |
| M4 | unrelated `n/n` text added | **passes** | rc 0 |

M4 is the arm that constrains the others: without it the check is "correct" while
refusing every real roadmap, which is how a checker gets disabled rather than
fixed. It failed on the first implementation for exactly that reason.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

**The correction note deliberately does not repeat the wrong figure.** The first
draft quoted `35/35` verbatim in the explanatory note, and the checker then read
that historical sentence as a live claim — correctly, since it could not tell a
correction from a claim. The note now describes the error in words.

**Numerators will go stale again.** This check cannot prevent that; it only
prevents a total from contradicting its own table. The v1.6 figure in particular
moves as #1063 closes, and nothing here will notice until someone re-runs `gh`.

Refs: #2123 (this work), #2103 (hand-typed figures in docs — related but
distinct: figures that were true and went out of date), #2113 (the same
"generate it rather than type it twice" response to the same class of defect),
#1063 (the one open v1.6 story, and the follow-up that needs real hardware).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]