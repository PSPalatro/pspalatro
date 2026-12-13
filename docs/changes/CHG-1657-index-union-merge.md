---
type: change
status: archived
area: project
tags: [chg, index,union,merge]
created: |
---

# CHG-1657-index-union-merge

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

`docs/changes/INDEX.md` is one table with one tail, and every lane that lands a change appends one
row to it. Two lanes in flight therefore conflict **deterministically**, whether or not their work
overlaps. Measured over one 12-hour window of `main`:

    73 merges
    63 of the 135 commits touched docs/changes/INDEX.md

That is the whole of the conflict: a session's last four rebases produced exactly this one conflict
across lanes touching `src/main.c`, `src/ui/sidebar.c`, `src/ui/ui_cashout.c` and `src/colors.h`. It
is not merely annoying — each resolution needs a full re-verify (PSP build + host suite + golden),
because a hand-resolved conflict is code the gate has never seen, and the hand-resolution has already
produced two defects: a dropped `CHG-1615` row (which needed its own repair record, `CHG-1637`) and a
dropped closing brace in `src/ui/sidebar.c`.

Rebasing often is not the problem — at 73 merges/day every open PR is stale within minutes, and the
log shows other lanes folding `main` in for the same reason. The shared append point is.

## Approach

`.gitattributes` gains `docs/changes/INDEX.md merge=union`. Git's built-in union driver keeps both
sides' appended lines, which is what an append-only table wants.

Verified rather than assumed, in a scratch repository and then in this one: two lanes each appending a
row produce **both rows and zero conflict markers**, on a merge *and* under `git rebase` — including a
second rebase onto a further-advanced `main`, where the lane's own row appears **exactly once** (union
does not duplicate a line both sides already agree on).

**Union only ever adds, so it needs a detector.** If two lanes modify the same row rather than
appending different ones, both versions are kept and no marker appears — silent corruption instead of
a merge to resolve. Nothing detected that, and `main` carried the signature twice already:
`CHG-1059-voucher-booster-undiscovered.md` and `CHG-1549-chip-popup-chips2.md` each appeared as two
rows. So the change ships with rule 2b in `scripts/check-doc-index.py`, and the two duplicates are
removed in the same commit so the rule can be a gate rather than a report.

**Keyed on the record filename, not the leading id.** One issue whose work lands in two changes gets
two records under one id by design — `main` carries `CHG-1545-boss-rule-parity` and
`CHG-1545-boss-rules` — and `check-chg-record.sh` rule 2a sends the second to a derived issue. Two
rows naming the same *file* are not legitimate; two rows sharing an *id* are. Case 23 of the selftest
asserts that distinction, so a future tightening of the rule cannot quietly reject the legal pair.

## Why the table is not removed

Dropping the shared file is the larger fix and was rejected as part of this change: 32 of 118 records
carry no `| Field |` header, and the rows hold *curated* descriptions that appear nowhere else
(`CHG-005-run-setup-layout.md`'s row names two files in one entry). Removing the index means migrating
that metadata into 118 records or accepting its loss — a separate decision, and not a prerequisite for
removing the conflict.

## Verification

- The conflict is reproduced, and the fix proven, in a scratch repo: merge, rebase, and a second
  rebase (no duplication).
- The same test run **in this repository** against the real `.gitattributes`: `git check-attr merge --
  docs/changes/INDEX.md` reports `union`, and two lanes appending a row merge with both rows present
  and `grep -c '^<<<<<<<'` at 0.
- The duplicate check bites on the real corpus: before the cleanup it reported
  `duplicate row: docs/changes/INDEX.md names CHG-1059-… twice (lines 28 and 32)` and the same for
  `CHG-1549-…`; after it, the gate is green over 91 documents.
- It does **not** fire on the legitimate `CHG-1545` id pair, which is the false-positive that would
  make the rule worse than useless.
- `tests/unit/check_doc_index_selftest.sh` — 23 cases, including the new 22 (the duplicate is caught)
  and 23 (an id pair with two different records is not).
- `make test` — the host suite.

## Follow-ups

- The 32 headerless records still hold no `Owner`/date of their own; only their index rows do. If the
  table is ever removed, that is the migration to plan.
- `check-chg-record.sh` rule 4 (one added row per added record) still counts *added lines* rather than
  distinct rows. Union cannot create a second row for one record, so the rule is not weakened by this
  change, but it is the rule that would need revisiting if a lane ever legitimately edits its own row.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
