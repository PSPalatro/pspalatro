---
type: doc
status: done
area: project
tags: [chg, tests, docs]
---

# CHG-2113-anim-coverage-verdict

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-11 |
| Last updated | 2026-10-11 |
| Owner | build agent |

## Context

`docs/design/animation-coverage-2026-09-15.md` states a verdict in prose and carries the rows it was
derived from in §2. The two disagreed for months — the prose said 33 rows / 29 wired / 5 partial
while its own table parsed to 37 rows / 29 wired / 7 partial / 1 not audited — and `docs/STATUS.md`
restated the prose's numbers, so the page a reader opens first under-reported the shortfall by two.

Nothing caught it because both figures were hand-maintained. The table grows whenever a requirement
is probed; nothing forces the prose to follow.

## Approach

Derive the figures from the table and assert them against **both** documents, rather than copying
them by hand again.

`tests/unit/check_anim_coverage_verdict.sh` parses the `| N.N | ... | <status> |` rows and classifies
each status cell by its leading word — so `partial (label granularity)` counts as partial and
`not audited` counts as not audited. The table is the authority; the prose is asserted, never read
for figures. It then checks that every row is classified (a status spelling the derivation does not
handle is a failure, not a silent zero) and that `STATUS.md` states the derived denominator and split.

Wired as `check-anim-coverage-verdict` into `tests/unit/Makefile`'s `run` target, so it runs under
`make test` alongside the other doc gates.

**Verified failing before fixing**: with `STATUS.md`'s prose reset to the stale
`29 wired, 5 partial, 0 unimplemented`, the check fails and names the line. A gate that cannot fail
is not a gate, so this was run against the exact drift that was live.

## Current figures, derived

37 rows: **31 wired, 5 partial, 1 not audited**. The prose in the coverage doc no longer carries the
old 33-row sentence at all; the drift that remained was in `STATUS.md`, which is corrected here.

## Tasks

- [x] Derive the figures from the §2 table
- [x] Assert them against `STATUS.md`
- [x] Wire the gate into `make test`
- [x] Prove it fails on the drift that was live

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification — n/a, doc figures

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
