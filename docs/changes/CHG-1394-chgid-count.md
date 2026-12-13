---
type: change
status: archived
area: project
tags: [chg, chgid,count]
created: |
---

# CHG-1394-chgid-count

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

CHG-1355's case for issue-derived record ids rests on a count, and the count was off by two. The
claim, in five places on `main`:

```
docs/changes/CHG-1355-chg-record-id.md:23   Six duplicate ids across the 32 counter-numbered records (001, 003, 005, 006, 007, 008)
docs/changes/INDEX.md:47                    ...that scheme left six duplicate ids on main, 001/003/005/006/007/008
docs/project/GIT_WORKFLOW.md:102            ...the counter-numbered series left six duplicate ids on main (001, 003, ...)
scripts/check-chg-record.sh:8               ...which is how six duplicate ids (001, 003, 005, 006, 007, 008) reached main
scripts/workflow/chg-new.sh:13              ...left six duplicate ids on main: 001, 003, 005, 006, 007, 008
```

What `main` actually holds, re-derivable with one command:

| id | files | kind |
|---|---|---|
| 001 | `docs/changes/CHG-001-menu-ui-fixes.md` + `docs/changes/archived/CHG-001-menu-ui-fixes.md` | the **same record** archived |
| 003 | `docs/changes/CHG-003-opencode-maestro-audit.md` + its archived copy | the **same record** archived |
| 005 | `CHG-005-run-setup-layout.md` next to `CHG-005-sprite-poc.md` | genuine collision |
| 006 | `CHG-006-asset-pipeline-standardisation.md` next to `CHG-006-shop-item-disappear.md` | genuine collision |
| 007 | `CHG-007-joker-blank-squares.md` next to `CHG-007-sprite-loop.md` | genuine collision |
| 008 | `CHG-008-asset-storage-org.md` next to `CHG-008-pause-overlay.md` | genuine collision |

So six ids appear twice, but only four are collisions — two different records sharing one id.
`docs/changes/archived/` is an archive of older copies, not a second live series: a record stored in
both places carries the same filename and the same id by design.

Why this is worth a change rather than a shrug: the count is the counter-example the whole CHG-1355
argument is built on, and a reader who audits it (as the golden-README lane did, and as this lane
had to, to write the sentence correctly) finds the two archive copies and has to decide whether they
count. Worse, "six duplicate ids" invites a future session to hunt for six colliding records when
only four ids are actually double-used. The precise numbers make the argument stronger: the counter
scheme produced four real collisions; the issue scheme produced zero across its 20 records.

## Approach

Correct every carrier so it states both numbers: six ids appear twice; four of them (005–008) are
genuine double-use collisions; 001 and 003 appear twice because the same record exists in both
`docs/changes/` and `docs/changes/archived/`. The five carriers are the CHG-1355 record, its INDEX
row, `docs/project/GIT_WORKFLOW.md`, and the header comments of `scripts/check-chg-record.sh` and
`scripts/workflow/chg-new.sh` — the two scripts that carry the rule forward, so they are where a
wrong count does the most damage.

Deliberately no behaviour change. The gate's pathspec is `docs/changes/CHG-*.md`, which never matched
`docs/changes/archived/...`, so the archive copies were always out of scope for it — the verdict is
identical before and after, and this is a documentation correction only.

## Tasks

- [x] correct all five carriers
- [x] prove the counter-example survives the correction
- [x] prove the gate's behaviour is untouched

## Verification

- `git ls-tree -r --name-only github/main docs/changes/ | grep -E 'CHG-00[1-8]-'` reproduces the
  table above: 001 and 003 are one filename each appearing in `docs/changes/` and
  `docs/changes/archived/`; 005–008 are two different filenames per id.
- `grep -rn 'six duplicate'` over the tree returns only the annotated correction inside
  CHG-1355 (`Counts corrected in CHG-1394`), so no carrier still claims six collisions.
- `bash -n scripts/check-chg-record.sh scripts/workflow/chg-new.sh` — both parse (comment-only edits).
- gate behaviour unchanged: a planted `CHG-001-probe.md` (id 001, already on main) is still refused
  (rc=1, "ids are the issue number, so another branch has already landed this issue's record"), and
  the branch's own record passes (rc=0). The planted file was removed afterwards.
- `bash scripts/check-context.sh` rc=0.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `.opencode/agents/context/<role>.md` (if file ownership changed)
  - [ ] `.opencode/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `.opencode/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] `docs/project/GIT_WORKFLOW.md` — the same count is stated there
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- The distinction to keep: "ids appearing twice" (six in that series) is not "collisions" (four).
  Any future summary of this evidence should give both numbers, or the audit trail misleads again.
- The gate's added-row counter is content-diff based, so rewriting the CHG-1355 INDEX row in place
  makes it report `2 row(s) added` for one record. Harmless here — noted in case a stricter check
  ever reads that number.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
