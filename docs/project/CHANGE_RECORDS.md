---
type: doc
status: done
area: project
tags: [change_records]
---

# PSPalatro Change Records

**Current** — The change-record lifecycle — what needs a record and when.
Every non-trivial change must have a record in `docs/changes/`. This is the audit trail.

## Before starting work

1. Run `/new-change description: <kebab-name>` to create a CHG file
2. Fill in Context and Approach sections
3. Status: `In Progress`

## After completing work

1. Update the CHG with what was actually done (Tasks checked, Notes)
2. Status: `Done`
3. Write its index row — `docs/changes/rows/<record>.row` for a change above
   CHG-2479 (the scaffold does this), or a row in `docs/changes/INDEX.md` at or below
   it. `INDEX.md` is closed to new rows (#2479).

## The index row (#2479)

The index is one logical table with two sources. `docs/changes/INDEX.md` holds the
historical rows; from CHG-2479 each change writes its own row to
`docs/changes/rows/CHG-<issue>-<slug>.row`, a file holding exactly one table row and
nothing else — no header, no prose. (Rows above the cutover that are still in
`INDEX.md` belong to lanes that were in flight when it landed; the gate judges only
what a branch adds, so they stay where they are.)

```
| 2490 | CHG-2490-example.md | one sentence on what changed | build agent | 2026-10-19 |
```

One file per change is what makes the merge safe: two lanes add two files, and git merges
that without a conflict. Appending both rows to one table conflicts on the tail every
time, and GitHub's merge commit does not apply the repository's `merge=union` driver, so
the local escape never reached the server. `scripts/check-chg-record.sh` refuses a new
row in `INDEX.md` above CHG-2479 and points here; `check-doc-index.py` reads both sources
as one index, so coverage and duplicate-row detection still hold.

Why the table was not simply generated: its rows carry curated descriptions that appear
nowhere else, so generation would first have to migrate every historical row into its
record — CHG-1657's *Why the table is not removed* is the measurement.

## What counts as "non-trivial"

- New feature or mechanic
- Bug fix (not a one-line typo)
- Refactor affecting multiple files
- Build system changes
- UI/layout changes

## Context sync requirement

Every CHG must include a Context sync section. If the change alters file ownership, key file locations, or architecture docs, update the relevant context files and run `bash scripts/check-context.sh`.

## What doesn't need a CHG

- Typo fixes
- Comment updates
- Whitespace/formatting
- Merge commits (the CHG is on the feature branch)
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
