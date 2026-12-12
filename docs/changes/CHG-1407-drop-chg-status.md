---
type: change
status: archived
area: project
tags: [chg, drop,chg,status]
created: |
---

# CHG-1407-drop-chg-status

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

The `Status` column of `docs/changes/INDEX.md` and the `| Status | … |` field of every
record were hand-written workflow state that nothing maintained and nothing checked.
Measured on `main` (`4512a4a2`) before this change:

| Value found | Rows | What it was true of |
|-------------|------|---------------------|
| `In review` | 55 | merged, weeks earlier |
| `Draft` | 3 (4 bodies) | two dated `2026-07-04`, untouched since |
| `Committed` | 4 | the counter-numbered series (`001`, `003`, `009`, `010`) |
| `Committed / Done`, `Done / Committed` | 4 | the same series, compound |
| `Fixed`, `Merged` | 2 | `004`, `011` |

Seven distinct values, no allowed set, and `scripts/check-chg-record.sh` never looked at
the field — it validates the filename, the H1, the row's id, and one added row per added
record. `TEMPLATE.md` shipped `| Status | Draft |`, the one value a landed record can
never truthfully hold.

**Why it cannot self-correct.** The gate requires a branch to add its own record and that
branch's PR is what lands the change, so a record on `main` is a record whose change
landed. `In review` on 55 merged rows is not 55 rows someone forgot to flip; it is the
only value the workflow ever produced. Nothing runs at land time to change it and nothing
goes red when it drifts — the same shape as the version number retired in CHG-1401, whose
doctrine this follows: derive what the repository can answer for itself, and delete the
field when it cannot.

Found while sweeping, and fixed here: rows `1362` and `1401` carried **bare `||`** in
their descriptions, which splits a Markdown table cell — the index rendered those two
rows as 8 columns where the table has 6. The sweep was rewriting both rows to drop the
Status cell anyway, and the new check 6 enforces exactly the well-formedness they broke.

## Approach

Status *is* reachability: the record is on `main` ⇔ the change landed. So the field is
deleted rather than rewritten, and the one distinction it tried to carry — a record not
yet landed — is expressed by *where the record is*, which cannot drift: a branch's record
exists only in that branch until its PR merges, and records that are not changes live in
`docs/changes/archived/`.

- `docs/changes/TEMPLATE.md` — the `| Status | Draft |` row is gone, so every scaffolded
  record is born without the field.
- `docs/changes/INDEX.md` — the column is dropped from the header, the separator and all
  69 data rows (71 lines). Cell removal is positional on well-formed rows and
  value-matched on the two broken ones, with each rewritten row asserted to keep its id
  in column 1 and its date in the last column.
- 76 files (73 live records + 2 archived + the template) — the 76 `| Status |` lines
  removed. Five live records never carried the field. `CHG-1288` landed while this branch
  was open; the sweep is deterministic and was re-run over the rebased tree, so its row
  and its record are in the new format too — no hand-merge of a rebase conflict.
- `scripts/workflow/chg-new.sh` — no longer writes the `Draft` cell into the row it
  appends (it already copies `TEMPLATE.md`, so the record itself needed no change).
- `scripts/check-chg-record.sh` — two fail-closed checks so the cell cannot creep back:
  - **5.** an added record must not carry a `| Status |` field;
  - **6.** each added INDEX row must carry the table's column count, escaped `\|`
    discounted — which catches a branch cut before this retirement that still lands the
    dead cell.

Rejected: repurposing the field to two non-decaying values (`Change` / `Plan`, since a
spec never stops being a spec). It was the offered alternative on #1407 and is defensible,
but it keeps a field whose only workflow meaning is still a hand-written restatement of
reachability, and it costs a per-record judgement call across 77 files for information the
row's description already carries.

Known consequence, deliberate: **this is a breaking change for in-flight branches.** A
branch cut before this lands fails check 5 or 6 — CI and the pre-commit hook both run the
gate — until it drops the cell; the failure names CHG-1407 and the edit is one line.
Fail-closed is the point: the alternative is a check that tolerates the drift it exists to
prevent (#1299).

## Tasks

- [x] Sweep the index (69 rows) and the 76 record/template files
- [x] Stop `chg-new.sh` writing the cell
- [x] Two fail-closed gate checks + the gate's header contract
- [x] Negative-test both checks — a check that cannot fail is the defect: both returned
      rc=1 with their message, and the gate returned to rc=0 once the injected drift was
      reverted
- [x] `make test` and both gates green

## Verification

- [x] `bash scripts/check-chg-record.sh` — rc=0, `✅ change record ok (1 record(s), 70 row(s) added)`
- [x] negative test: a `| Status |` line in the record → rc=1,
      `CHG-1407-drop-chg-status.md — carries a '| Status |' field; that field was retired in CHG-1407 … Delete the line.`
- [x] negative test: an added row carrying a Status cell → rc=1,
      `docs/changes/INDEX.md — an added row has 6 column(s); the table header has 5. Drop the retired Status cell (CHG-1407).`
- [x] `bash scripts/check-context.sh` — rc=0, all references valid
- [x] `make test` — rc=0, `All suites passed`
- [x] well-formedness: all 71 `|` lines of the index split to 5 columns, uniformly
      (69 data rows + header + separator; before the sweep, 2 of the 69 rows were
      malformed at 8 columns)

## Context sync

- [x] No — change is internal, no context update needed

<!-- This changes the change-record process (docs/changes + the two scripts that write
     and check it), not file ownership, key paths or architecture.
     docs/project/GIT_WORKFLOW.md states the record+row requirement but never the field,
     so no context file documents the retired behaviour. -->

## Notes

- Before → after: 7 status values → 0; 69 rows holding a status cell → 0; 76 files
  carrying the field → 0.
- The gate stays branch-local (#1299 doctrine): only the records and rows a branch adds
  are examined, so main's own history cannot make the gate red.
- Related: CHG-1369 and CHG-1401 (the version counter, the same silent-decay class),
  CHG-016 (verification that can actually fail).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
