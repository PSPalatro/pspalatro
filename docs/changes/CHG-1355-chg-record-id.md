---
type: change
status: archived
area: project
tags: [chg, chg,record,id]
created: |
---

# CHG-1355-chg-record-id

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-11 |
| Last updated | 2026-09-11 |
| Owner | build agent |

## Context

A CHG id was picked by hand out of `docs/changes/INDEX.md`: `/new-change` step 2 read "next =
`max(NNN from INDEX) + 1`" from the working tree. That table cannot see another session's
in-flight branch, so two lanes compute the same number by construction — three collisions in a
single day (the #1345, #1349 and #1352 lanes). It was not new either: `CHG-005` and `CHG-006`
are each already duplicated on `main` (`CHG-005-run-setup-layout.md` next to
`CHG-005-sprite-poc.md`; `CHG-006-asset-pipeline-standardisation.md` next to
`CHG-006-shop-item-disappear.md`).

Across the 32 counter-numbered records, six ids appear twice — but only four are collisions, two
different records sharing one id: 005, 006, 007, 008 (`CHG-007-joker-blank-squares.md` next to
`CHG-007-sprite-loop.md`, and the same shape at 005, 006 and 008). The other two, 001 and 003, are
one record each present in both `docs/changes/` and `docs/changes/archived/` — an archive copy, not
a second record. Zero collide across the 20 issue-numbered records that ran alongside them, each
mapping to its issue (#852 score overflow, #988 focus UI, #999 state overlays, #1054 v1.6 audit,
#1078 raw analog readout). The repo had already run the experiment. (Counts corrected in CHG-1394 —
#1394; the earlier wording said "six duplicate ids", which conflated the two archive copies with the
four real collisions.)

Nothing detected the collision: `pre-merge-check.sh` step 0 only required that the branch
*added* ≥1 `docs/changes/CHG-*.md` (branch-local since #1299). It never checked id uniqueness,
nor that the filename, the record's H1 and the INDEX row agreed — a wrong id was a silent pass.

## Approach

Make the id the thing that cannot be taken twice, and make the rule mechanical.

- **A CHG id is the issue the branch serves.** Every branch already claims exactly one issue
  (GIT_WORKFLOW step 0), so the id needs no allocation and cannot race a sibling session.
- `scripts/workflow/chg-new.sh <issue> <kebab-name> [description]` scaffolds the record from
  `docs/changes/TEMPLATE.md` (H1, `Created`/`Last updated`/`Owner`/`Status`), appends the INDEX
  row, and refuses an id already used in the tree, in `INDEX.md`, or on the mainline base.
- `scripts/check-chg-record.sh [base]` is the fail-closed gate: the branch added a record; the
  id is unique against the mainline base and among the branch's own records; the id reads
  identically in the filename, the H1 and the INDEX row; a row lands for every record. An
  unresolvable base ref fails rather than skips — a skipped check is how the count-only gate
  passed for months.
- It is **branch-local**: only the records and rows *this branch adds* are checked, so the six
  historical duplicates stay as record instead of making `main` red on day one. Renumbering
  merged records buys nothing.
- Wired into `pre-merge-check.sh` step 0, replacing the count-only block; the base-ref rules
  (real mainline `github/main`, never the stale `origin` mirror, never `@{upstream}`) moved into
  the gate's header where they are enforced.
- Advisory, not fatal: a branch name carrying an issue that differs from the record's id gets a
  warning — odd branch names are legitimate, silent disagreement is not.

Rejected: keeping the counter with a remote-aware allocator and an atomic claim ref. It needs a
claim push, a retry loop and a scan of every live branch to defend a number the issue already
provides.

## Tasks

- [x] `scripts/workflow/chg-new.sh` — scaffold record + INDEX row, refuse duplicate ids
- [x] `scripts/check-chg-record.sh` — fail-closed, branch-local validation
- [x] Wire into `scripts/pre-merge-check.sh` step 0
- [x] Docs: `.opencode/commands/new-change.md`, `.opencode/project/GIT_WORKFLOW.md`,
      `docs/changes/TEMPLATE.md`, `scripts/README.md`
- [x] Prove the gate can fail (three planted probes)
- [x] Build + host tests + `check-context.sh`

## Verification

- Gate green on this branch's own record:
  `✅ change record ok (1 record(s), 1 row(s) added)` / `CHG-1355: filename, H1 and INDEX row
  agree; id unique on github/main` (rc=0) — and again inside the full pre-merge gate.
- Planted probes, each cleaned up afterwards (`INDEX.md` restored to `5fdfe35d…`, byte-exact by
  `shasum -a 256`):
  - **A — id already on the base** (`CHG-001-probe-collision.md` + row):
    `❌ CHG id 001 already exists on github/main as CHG-001-menu-ui-fixes.md` → rc=1
  - **B — H1 disagrees with the filename** (`CHG-1401-probe-h1.md` with H1 `# CHG-1401-wrong-slug`):
    `❌ H1 reads '# CHG-1401-wrong-slug', expected '# CHG-1401-probe-h1'` → rc=1
  - **C — record added, row not added**: `❌ no row in docs/changes/INDEX.md` and
    `❌ 2 record(s) added but only 1 row(s) added` → rc=1
  - Negative control: the pre-existing `CHG-005` ×2 and `CHG-006` ×2 on `main` do not trip the
    gate — it is green with them present.
- Usable before the first commit: the gate ran green on the untracked scaffold (it reads
  committed, staged and untracked records).
- `chg-new.sh` refused nothing it should have accepted — it produced this record and its row.
- `bash scripts/check-context.sh` → `✅ Context check passed — all references valid` (rc=0).
- `PSP_LATRO_SKIP_CPPCHECK=1 bash scripts/pre-merge-check.sh` → `✅ All pre-merge checks passed`
  (rc=0): step 0 `✅ PASS: check-chg-record.sh`, `✅ PASS: make clean && make`,
  `✅ PASS: make test` (all suites), asset/reachability gates, memory budget
  `13409 KB free (budget: 11776 KB)`. cppcheck skipped — no C/H file changed, as the pre-commit
  hook does.

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `.opencode/agents/context/<role>.md` (file ownership unchanged)
  - [ ] `.opencode/project/CONTEXT.md` (no key file or constraint changed)
  - [ ] `.opencode/project/REFERENCES.md` (no skill or doc added/removed)
  - [ ] `docs/ARCHITECTURE.md` (no layer change)
  - [x] `.opencode/project/GIT_WORKFLOW.md` — change-record section: id source, scaffold, gate
  - [x] `.opencode/commands/new-change.md`, `docs/changes/TEMPLATE.md`, `scripts/README.md`
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- The gate reads untracked records deliberately, so it is usable immediately after scaffolding
  rather than only after the first commit.
- `chg-new.sh` rejects a description containing `|` — an unescaped pipe would break the INDEX row.
- Legacy numbering: records 001–032 keep their hand-taken ids. The gate only judges what a branch
  adds, so the historical duplicates are documented, not rewritten.
- Out of scope, observed while running the gate on `main` (`65dcc9ef`) — report, don't fix here:
  1. `tests/integration/golden/README.md` named the superseded `3e98fde0…` menu golden that
     CHG-023 re-anchored to `bd35b485…` — fixed in CHG-1358 (#1358), which replaced the quoted
     shas with a pointer to `golden.json` as the authoritative anchor.
  2. The EBOOT/XMB title on `main` built as **`PSPalatro vv0.14.2`** (`Makefile:243` prefixed
     `PSPalatro v` to `git describe --tags --abbrev=0`, which already returns `v0.14.2`) — fixed
     on `main` by CHG-1362 (#1362) while this follow-up was open. The other half still stands:
     `main` has no `VERSION` file, and the VERSION-based versioning (with the `AGENTS.md` text
     naming it the single source of truth) exists only on `project-isolation/psp-self-contained`
     (`cfd5adfa`, `447426a5`) — that merge is the remaining resolution, not a change on `main`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
