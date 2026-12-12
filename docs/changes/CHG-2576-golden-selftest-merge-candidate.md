---
type: doc
status: done
area: project
tags: [chg, tests, golden, selftest]
---

# CHG-2576-golden-selftest-merge-candidate

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-22 |
| Last updated | 2026-10-22 |
| Owner | build agent |

## Context

`check_golden_fixtures_selftest.sh` (#2565) ends with "the committed map passes the closure" and
asserts the checker exits **0**. The checker also judges golden *anchors*, and a branch that
re-records a golden anchors it to a branch commit — those anchors fail by design without
`--merge-candidate`. So the case returns 1 on every branch that re-records, and it did so on #2570
and #2572 the moment it reached `main`: `make test` went red on both open PRs for a reason neither
branch caused, blocking both merges.

It passed on #2565's own branch because that branch re-recorded nothing (every anchor was on main),
which is exactly the shape of a check that is only green where it was written.

## Approach

- Pass `--merge-candidate "$(git rev-parse HEAD)"` — the argument `pre-merge-check.sh` and the PR
  gate already use — so anchors are judged against the tree under test.
- Keep asserting the closure's own line, which is the thing the case is named for.
- On `main` the candidate *is* main, so the strict rule is unchanged there.

## Tasks

- [x] The case passes a merge candidate, with the reason recorded beside it
- [x] Verified on `github/main`: 73/73
- [x] Verified on #2572's post-merge tree, whose three shop goldens anchor to `4e677771`:
      73/73, where the unpatched script reports `FAIL: the committed map passes the closure`

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [ ] Visual verification — not needed: no drawn pixel changes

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
