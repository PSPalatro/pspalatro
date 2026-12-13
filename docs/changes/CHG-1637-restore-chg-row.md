---
type: change
status: archived
area: project
tags: [chg, restore,chg,row]
created: |
---

# CHG-1637-restore-chg-row

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

`github/main` is red: `python3 scripts/check-doc-index.py` fails on it with

```
unindexed: docs/changes/CHG-1615-lease-false-failure.md is not named by docs/changes/INDEX.md
```

That check runs in the commit lane (`scripts/pre-commit-checks.sh`) and as step 0h of
`scripts/pre-merge-check.sh`, so **every lane's commit and gate failed** for as long as it was red.

Measured on `github/main` at `18881e67`:

- `09a0d4f8` ("fix(dev): the claim guard decides on the ref's state, not the push exit code (GH #1615)")
  added the record *and* its row; it is an ancestor of `main`, and it is the only commit in full history
  (`git log -S CHG-1615 --full-history`) that ever touched that string.
- `git show github/main:docs/changes/INDEX.md | grep -c CHG-1615` → `0`, and the index held **173 rows
  against 174 `CHG-*.md` records**.
- The PR that carried the commit (#1626, merge `59589cbc`) reports **no `docs/changes/INDEX.md`** in its
  changed-file list, although its own commit modified that file: the row was lost between the commit and
  the merge.

The index appends single-line rows at the same place on every branch, so it conflicts on nearly every
concurrent merge and the resolution is done by hand. This is the second loss observed today — an earlier
pass found six records with no row at all — and the first one that took the *gate itself* red.

## Approach

Restore the row verbatim from the commit that introduced it, and assert the invariant rather than the
single file: after the change the index must hold one row per `CHG-*.md` record (174 and 174), which is
what makes this class of loss visible instead of a file-by-file name check.

The durable half already exists — `scripts/check-doc-index.py` is what caught this — so this change adds
no new check. It records the cause so the next resolver of an `INDEX.md` conflict knows what they are
looking at: keep both sides' rows, then run the check before pushing.

## Tasks

- [x] Restore the `CHG-1615` row in `docs/changes/INDEX.md`
- [x] Assert rows (`174`) == `CHG-*.md` records (`174`) on the branch
- [x] Filed the failure as #1637 with the measurements above

## Verification

- [x] `python3 scripts/check-doc-index.py` — clean on this branch
- [x] Row count equals record count on this branch (174/174)
- [x] `bash scripts/check-chg-record.sh` — clean
- [x] `make pre-merge-check` (docs-only delta; `PSP_LATRO_SKIP_CPPCHECK=1` as documented for local runs)

## Context sync

- [x] No — this restores an index row; no context document changes

## Notes

The row text is taken verbatim from `09a0d4f8` rather than retyped, because `docs/changes/INDEX.md` rows
are long and a retyped description cell silently mangles (the same caution the operations notes carry for
resolving this file's conflicts).

A second landing of #1615 is not possible under the change-record gate (`check-chg-record.sh` refuses an id
already on the base), which is why this repair carries its own issue (#1637) and its own record: the
distinction between "a record" and "a row about a record" is exactly what the gate is keyed on.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
