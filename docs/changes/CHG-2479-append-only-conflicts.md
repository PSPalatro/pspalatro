---
type: doc
status: done
area: project
tags: [change, tooling, merge, makefile, index, 2479]
---

# CHG-2479-append-only-conflicts

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

Two files were append-only lists that **every** feature touched, and both conflicted on
merge even when the two features were unrelated:

- `docs/changes/INDEX.md` — one Markdown table; a change appended its row to the tail.
- `tests/unit/Makefile` — `.PHONY` and `CHECK_TARGETS` were two hand-typed lists; a change
  adding a `check-*` target appended its name to both.

Measured on 2026-10-19: three conflicts in one session (`INDEX.md` once,
`tests/unit/Makefile` twice), each resolved by hand, plus two false "conflicting" reports
from GitHub's stale `mergeable` cache. The Makefile conflicts were guaranteed: `.PHONY`
and `CHECK_TARGETS` are single logical lines, so two lanes adding different names edit the
**same line** and git has nothing to reconcile but a whole-line choice.

`INDEX.md` already carries `docs/changes/INDEX.md merge=union` from CHG-1657, and that
driver works — for a **local** merge or rebase. It cannot help the merge this repository
actually performs: GitHub computes the merge commit server-side and does not run
repository merge drivers. Verified in a scratch repository: with the driver, merging two
lanes that each appended a row is clean; with the driver removed (the GitHub-equivalent
path) it is `CONFLICT (content)` on the same file. So the branch that was green against
its base went red the moment a sibling landed, and the row was resolved by hand — a
hand-resolved index is content no gate has seen. That is the class CHG-1615 (a dropped
row) and CHG-1637 (its repair) already paid for.

Deriving the two lists does **not** finish the Makefile side on its own. A lane still has
to put its new `check-<name>:` rule *somewhere*, and the natural place is the end of the
check rules — so two lanes adding different checks insert different text at the same
point, and that is a conflict too. Measured on a scratch copy of the fixed tree: two lanes
each appending one `check-*` rule after `check-asset-source-prereq` merge with
`CONFLICT (content)` in `tests/unit/Makefile`, even though neither lane touches `.PHONY` or
`CHECK_TARGETS` at all. So the *definition* also needs a file of its own, for exactly the
reason the index row does: a file two lanes both add cannot conflict, a line they both
append to always can.

The issue recommended mechanism 2, *generate the lists*, and named a precedent:
`tests/unit/targets.mk` is generated from the suite blocks. The two files are not the
same kind of list, so the same mechanism is right for one and wrong for the other:

| list | can it be generated? | evidence |
|---|---|---|
| `Makefile` `.PHONY` / `CHECK_TARGETS` | **yes** | the names are already declared by the `check-*:` rules; the list is pure duplication of them (66 defined, 58 pooled before this change) |
| `INDEX.md` | **no, not for one ticket** | a row carries a curated description that exists nowhere else, and there are ~520 rows. CHG-1657 measured the same thing and rejected removing the table for it: *"32 of 118 records carry no `| Field |` header, and the rows hold curated descriptions that appear nowhere else"*. Generation means migrating every historical row into its record first — a corpus migration, not a conflict fix |

## Approach

**`tests/unit/Makefile`: generate the list, from the file itself.**

`tests/unit/gen_check_targets.sh` reads the `check-<name>:` definitions out of the
Makefile and prints the names; the Makefile consumes it at parse time:

```make
CHECK_TARGETS := $(shell bash ./gen_check_targets.sh --phase)
.PHONY: all run test clean test_draw_shop $(SFEM_TARGET) $(shell bash ./gen_check_targets.sh --phony)
```

A new check no longer edits either list: no one can append to a list that is not written
down. `targets.mk`'s pattern was deliberately **not** copied here in its checked-in form:
a generated file is still a file two lanes regenerate, and its single `TEST_TARGETS = …`
line would conflict exactly as the `CHECK_TARGETS` list did. `$(shell …)` output is not a
file, so there is nothing to merge.

**...and a new check's definition is a file, for a check added after the cutover.**

Deriving the lists removes the *list* as a conflict point but leaves the *insertion point*
for a new rule: two lanes adding a check at the end of the check rules still both edit the
same region of `tests/unit/Makefile`. So a check added from now on is
`tests/unit/checks/<name>.mk` — one target and its recipe, nothing else — and the Makefile
includes the directory:

```make
CHECKS_DIR := checks
include $(sort $(wildcard $(CHECKS_DIR)/*.mk))
```

Two lanes adding a check add two different files and the Makefile itself is untouched by
either, so the merge cannot conflict on it. The historical rules stay where they are: this
is a rule for *new* checks, not a migration of 66 existing ones (a move that would have to
be done once, carefully, and would make this change's diff unreviewable).

The generator reads the Makefile **and** the fragments (`MK` plus `checks/*.mk`) rather
than only the Makefile: a generator that read one source would silently drop every new
check from `.PHONY` and the pool, which is precisely the "wired but never run" failure the
derivation exists to prevent (#1550, #2168). `check_gate_wiring.sh` enumerates the same set
for the same reason — a fragment target is checked by its `make -n` recipe like any other,
so a fragment cannot become a gate nobody proves runs.

The pool's membership lives in the generator as an explicit exclusion list, each line
with its reason (the pool runner itself, the suite runner, the two order-only selftests,
the baseline-refresh action, and three checks that are documented as manual/peripheral).
A *new* check is in the pool by default — the failure this guards against is a check
nobody remembers to wire, which was #1550/#2168. `CHECK_TARGETS` is fixed at parse time;
`check-phase` fails closed if it is empty, because an empty list would run no checks and
print a pass. The generator also refuses a tree where one `check-*` target is defined
twice: the second recipe silently replaces the first, and a deduplicating list would hide
it.

**`docs/changes/INDEX.md`: one row per change, not one table per change.**

Generation was rejected on the evidence above, so the next mechanism is the one that
removes the conflict without moving the content: a change writes its row to
`docs/changes/rows/CHG-<issue>-<slug>.row` — a file holding exactly one table row and
nothing else. Two lanes add two different files, and git merges added files without
asking anyone. The historical table stays exactly as it is (nothing migrated, no
description lost) and is **closed to new rows** at CHG-2479, so the cutover is enforced
rather than suggested:

- `scripts/workflow/chg-new.sh` writes the fragment for an id above 2479, and the
  historical row for an id at or below it (an in-flight lane is unaffected).
- `scripts/check-chg-record.sh` looks for a row in either source (rule 3b), counts an
  added fragment as the added row (rule 4), refuses a fragment that is not exactly one
  row naming its own record (4b), and **fails a branch that adds a row for an id above
  the cutover** (4c) — a lane that appends to the table reintroduces exactly the conflict
  this change removes.
- `scripts/check-doc-index.py` reads the table and the fragments as **one logical
  index**: coverage (rule 2) counts a record whose row is a fragment, the duplicate-row
  rule (2b) spans both sources, and a fragment holding more than one row or the wrong
  number of cells is refused. The corpus walk only reads `.md`, so a `.row` is not a
  document and needs no marker or index of its own.
- `docs/changes/INDEX.md` gained one pointer line above the table, so a reader who opens
  the index still learns where new rows are.

`merge=union` stays for the historical table. It is not the mechanism any more — it is
the local convenience for the lanes still appending to a table that is being closed.

## Reproduction

Both directions were run in a scratch repository holding the real `INDEX.md` and a
Makefile with the same append shape.

Before — two lanes, each appending a distinct row and target, merged:

```
$ git merge lane-b
Auto-merging docs/changes/INDEX.md
Auto-merging tests/unit/Makefile
CONFLICT (content): Merge conflict in tests/unit/Makefile
Automatic merge failed; fix conflicts and then commit the result.
```

`docs/changes/INDEX.md` merged only because the local driver ran. With `.gitattributes`
removed — what GitHub's merge does — the same merge gives:

```
CONFLICT (content): Merge conflict in docs/changes/INDEX.md
CONFLICT (content): Merge conflict in tests/unit/Makefile
```

After — the same two lanes against this branch, each adding one record, one row fragment
and one check fragment, and touching no shared file:

```
$ git merge lane-b
Merge made by the 'ort' strategy.
 docs/changes/CHG-9002-b.md       | 24 ++++++++++++++++++++++++
 docs/changes/rows/CHG-9002-b.row |  1 +
 tests/unit/checks/lane-b.mk      |  2 ++
 3 files changed, 27 insertions(+)
 create mode 100644 docs/changes/CHG-9002-b.md
 create mode 100644 docs/changes/rows/CHG-9002-b.row
 create mode 100644 tests/unit/checks/lane-b.mk
exit=0

$ git diff --stat <base>...HEAD       # neither shared file appears
 docs/changes/CHG-9001-a.md       | 24 ++++++++++++++++++++++++
 docs/changes/CHG-9002-b.md       | 24 ++++++++++++++++++++++++
 docs/changes/rows/CHG-9001-a.row |  1 +
 docs/changes/rows/CHG-9002-b.row |  1 +
 tests/unit/checks/lane-a.mk      |  2 ++
 tests/unit/checks/lane-b.mk      |  2 ++

$ bash tests/unit/gen_check_targets.sh --phase | grep '^check-lane-'
check-lane-a
check-lane-b

$ make -C tests/unit -n check-lane-a check-lane-b
bash ./check_lane_a.sh
bash ./check_lane_b.sh

$ python3 scripts/check-doc-index.py
docs corpus ok: 138 document(s) reachable from docs/README.md, all marked, every link resolves, every backticked repo path resolves

$ bash scripts/check-chg-record.sh <base>
  · CHG-9001: filename, H1 and INDEX row agree; id unique on <base>
  · CHG-9002: filename, H1 and INDEX row agree; id unique on <base>
  ✅ change record ok (2 record(s), 2 row(s) added)
```

The residual case — two lanes adding a *rule* to `tests/unit/Makefile` at the same
insertion point (the pre-fragment style) — still conflicts, which is why the fragment
directory exists:

```
$ git merge old-b
Auto-merging tests/unit/Makefile
CONFLICT (content): Merge conflict in tests/unit/Makefile
Automatic merge failed; fix conflicts and then commit the result.
exit=1
```

## Tasks

- [x] Reproduce the conflict for both files, including the driver-less path GitHub takes
- [x] Derive `.PHONY` and `CHECK_TARGETS` from the `check-*` rules (`gen_check_targets.sh`)
- [x] Refuse a duplicate `check-*` definition and an empty pool
- [x] Give a new check its own file: `tests/unit/checks/<name>.mk`, included by the
      Makefile, so two lanes adding a check add two files and touch no shared line
- [x] Read the fragments in `gen_check_targets.sh` and in `check_gate_wiring.sh`, so a
      fragment target is declared in `.PHONY`, runs in the pool, and is wiring-checked
- [x] `check-gen-check-targets-selftest` (itself defined in a fragment — dogfood): fragment
      discovery, duplicate definition, empty pool, and real-tree set equality
- [x] Add `docs/changes/rows/` row fragments, closed table at CHG-2479
- [x] Teach `check-doc-index.py` to read the table and fragments as one index
- [x] Teach `check-chg-record.sh` the fragment (lookup, count, shape, cutover)
- [x] Point `chg-new.sh`, `docs/project/CHANGE_RECORDS.md` and
      `docs/project/GIT_WORKFLOW.md` at the new row location
- [x] Selftest cases: fragment-only coverage, cross-source duplicate, malformed fragment
- [x] Prove the post-change merge is clean for both files

## Verification

- [x] `make -C tests/unit run` — exit 0: the pool's 59 checks and 109 suites all pass.
      The pool now includes `check-gen-check-targets-selftest`, which is defined in a
      fragment and proved by the wiring check like every other target.
- [x] `bash tests/unit/check_gen_check_targets_selftest.sh` — 11 cases: the pool is the
      set minus the documented exclusions, `.PHONY` is the whole set, an empty tree is
      refused, a duplicate definition is refused (same file, and across the Makefile and a
      fragment), a target-specific variable assignment is *not* a definition, a fragment's
      check is discovered, and the real tree's derived set equals its declared set
      (67 definitions, 59 pooled).
- [x] `bash tests/unit/check_doc_index_selftest.sh` — 47 cases, including the four new
      ones (43–46); the clean corpus line still prints `docs corpus ok`.
- [x] `bash tests/unit/check_gate_wiring.sh` — 47 passed, 0 failed (45 proved by recipe,
      22 with no `./check-NAME` script); the fragment target is among them.
- [x] `bash tests/unit/check_chg_scaffold_selftest.sh` — the scaffold's output passes the
      record gate unedited, now with the row in a fragment.
- [x] `bash tests/unit/check_chg_record_merge.sh` — a merge of main still passes and the
      branch-local rules still bite.
- [x] `bash tests/unit/check_chg_section_selftest.sh` — 10 cases. Its fixture wrote a
      CHG-9999 row into the shared table and the cutover rule correctly refused it; the
      fixture now writes the fragment the scaffold writes.
- [x] `bash tests/unit/check_test_targets.sh` — 109 suites, every one wired.
- [x] `make pre-merge-check` — exit 0 (change record, clean PSP build, the unit run
      above, cppcheck, assets, docs). Its step 0c reports *3 remote branches hold work
      not in main* — a findings verdict about other lanes' branches, not a failure of
      this one; the gate exits 0 with findings.
- [x] Two-lane merge of the real tree: both new rows and both new checks present, zero
      conflict markers, `check-doc-index.py` green over the merged index, and
      `check-chg-record.sh` accepts both added records (see **Reproduction**).
- [x] Controls on that merged tree, each expected-red:
      a second record under one id → `CHG id 9001 is used by two records in this branch`;
      one target in two fragments → generator exit 2 **and** `make check-phase` exit 2
      (fails closed, so an empty pool cannot print a pass);
      a deleted row fragment → `unindexed` + the corpus tally;
      the same record named by the table and a fragment → `duplicate row`, naming both
      sources.

## What I did not establish

- **GitHub's exact merge implementation.** The repository cannot call it. The claim that
  the server does not run the driver rests on this repository's measured conflicts *with*
  the driver in place (the issue's three), and on the driver-less scratch merge above
  reproducing the same conflict. If GitHub ever honours it, the fix is still correct — it
  just makes an unnecessary mechanism unnecessary.
- **That no in-flight lane still appends a row to `INDEX.md`.** Rule 4c allows an id at or
  below 2479 (the historical table, including this change's own row), so a lane cut before
  this landed is unaffected only while its id is at or below the line. A lane holding a
  later id — 2481's row is on main already — is refused and told to move its one row into
  a fragment, which is a one-file edit but still a rebase step someone has to do. Once
  those lanes drain the cutoff can be removed; until then a row below the line can still
  conflict locally, where union handles it.
- **A generated `INDEX.md`.** Deliberately not attempted: the migration it needs is
  measured above and is larger than this ticket.
- **That a lane will not append a check to `tests/unit/Makefile` out of habit.** The
  fragment rule is forward-only and nothing refuses the old style: a lane that appends a
  rule still works, and still conflicts the way this issue describes. A branch-local rule
  ("a `check-*` definition added above the base must be in `checks/`") would make it bite,
  and is a plausible follow-up; it is not here because 66 historical rules legitimately
  live in the Makefile, so the rule needs a base ref and a careful boundary.
- **The fragment include under `make -j`.** Fragments are included at parse time, before
  any recipe runs, so jobserver width cannot affect them; verified only in the serial and
  pooled `run` lanes, not with an explicit top-level `make -j`.
- **The tables' reader experience.** New rows are no longer inline in the index page; the
  pointer line and `CHANGE_RECORDS.md` are the only signpost. If that proves too quiet,
  a `make index` that renders the union is the natural follow-up — it was not built here
  because a regenerated checked-in table reintroduces the same conflict one level down.

## Context sync

- [x] `docs/project/CHANGE_RECORDS.md` — the row is now a fragment above CHG-2479, with
      the format and the reason.
- [x] `docs/project/GIT_WORKFLOW.md` — *Change records* states both sources and why
      appending conflicted; the one-worktree recipe names the fragment.
- [x] `docs/project/WORKFLOWS.md` — the pre-push description says "index row", not
      "`INDEX.md` row", and the test section says where a new check goes (a fragment).
- [x] `.gitattributes` — the union stanza now says what it is for, and what it could
      never do.

## Notes

- The cutover number is the issue id because that is the id scheme: `CHG-2479` is the
  first record whose row is a fragment-by-rule, and every later id is above it.
- `tests/unit/targets.mk` is unchanged. `TEST_TARGETS` was already generated; the two
  remaining hand-typed lists were the ones this change removes.
- The fragment cutover is forward-only: the 66 existing `check-*` rules stay in
  `tests/unit/Makefile`. Moving them would be a 66-file mechanical change that makes this
  diff unreviewable, and it is not needed to stop the conflict — an edit to an *existing*
  check is a local change, while two lanes *adding* checks are the append case.
- `make` does not track included files as dependencies; a fragment edit is read on the
  next invocation and the check targets are phony, so there is nothing to rebuild. The
  include is sorted, so `.PHONY` is deterministic.
- The pool's replay order is now alphabetical, because the set is sorted rather than
  curated. The phase's output is still deterministic — it is a function of the set
  instead of the order someone appended in.
- `check-unity-build-fidelity`, `check-asset-source-prereq` and `check-branch-reclamation`
  are defined but were never in the pool; they are named as exclusions with their reasons
  rather than silently dropped. Making them run is a separate decision.

## See Also

- [[docs/changes/CHG-1657-index-union-merge|CHG-1657]] — the union driver this change
  found insufficient at the merge path, and the measurement that the table cannot be
  removed cheaply
- [[docs/changes/CHG-1637-restore-chg-row|CHG-1637]] — the row a hand resolution lost
- [[docs/changes/CHG-2052-makefile-target-discovery|CHG-2052]] — the generated-list
  precedent (`targets.mk`)
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
