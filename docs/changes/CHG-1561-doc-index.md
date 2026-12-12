---
type: change
status: archived
area: project
tags: [chg, doc,index]
created: |
---

# CHG-1561-doc-index

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

`docs/` held 253 markdown documents and **two of them were named by the entry point**.
`docs/README.md` listed `STATUS.md`, `ARCHITECTURE.md`, `*.png` and `changes/`; the other 251 were
reachable only by `find`. 248 of the 253 carried no status marker, so a reader could not tell a
current spec from a spent audit. Nothing in the repository failed on any of it.

Measured on `github/main` at `8a33d199` (build `v2699`), 2026-09-19:

| Defect | Measurement |
|---|---|
| Entry point a stub | 2 of 253 documents named by `docs/README.md` |
| No status markers | 248 of 253 lead no line with one |
| The one page drifts | `docs/STATUS.md` (landed 2026-09-18 via #1556) stamped `4c546a60`/`v2691` and stated 15 open / 824 closed / 681 merged PRs; the next day the same figures read 16 / 825 / 683 at `8a33d199`/`v2699`. Every one hand-typed, none of them caught |
| Front page dead link | root `README.md` linked `docs/roadmaps/ROADMAP.md`, which does not exist |
| Broken relative links | 5 in `docs/` plus 4 in root files (`SUPPORT.md`'s four site-absolute paths, `CONTRIBUTING.md`'s `../docs/adr/0002-legal-posture.md` — `docs/adr/` was removed in `02ccb4d2`, 2026-06-26) |
| A supersede banner copied onto live documents | commit `ee545e70` pasted the asset-pipeline banner into four files. For `docs/design/component-library.md` — whose own text reads "single source of truth for every reusable UI element" — and `docs/design/specs/main-menu.md`, it declared live documents historical, and its `](ASSETS.md)` link resolved from the wrong directory in three of them |
| Root noise | 7 `verdict*.md` review-sweep artefacts beside `AGENTS.md`, referenced by nothing |
| Change records with no INDEX row | 6 records on `main` (`012`, `1025`, `1026`, `1070`, `1076`, `1078`) named by no row in `docs/changes/INDEX.md` — the gate checks the record a branch adds, so a missing row is invisible |
| No enforcement | nothing asserted reachability, marking or link integrity |

## Approach

1. **`docs/README.md` is the entry point.** Reading order by role, one row per document with a
   scoped one-liner, grouping by class rather than by folder. It defers figures to `STATUS.md` and
   carries no counts of its own.
2. **Five status markers**, on the first lines of a document: `Current`, `Reference`, `Historical`,
   `Proposed`, `Superseded`. Superseded material keeps its content and names what replaced it — flag,
   never delete, so the thread from a later artefact back to its cause survives.
3. **Three dated-record corpora are exempt from the per-file marker rule** — `docs/changes/`,
   `docs/audit/`, `docs/pipeline/` — because the date *is* the status. Each is indexed
   (`changes/INDEX.md`, and new `audit/README.md` / `pipeline/README.md`), and the check asserts every
   file inside a corpus is named by that corpus's index. Exempting the directory without that assertion
   is how audits become files nobody can find.
4. **`scripts/check-doc-index.py`** asserts reachability, marking, corpus indexing, link resolution and
   that the root README links the entry point. Wired into `scripts/pre-commit-checks.sh` (seconds-scale,
   one commit can break it) and as step 0h of `scripts/pre-merge-check.sh` — no CI job, per the lane
   rule. `tests/unit/check_doc_index_selftest.sh` drives each rule to failure against a throwaway
   corpus, and the missing-entry-point case is asserted to fail *closed* (exit 2, not a quiet pass).
5. **`scripts/doc-status.py`** generates the figures on `STATUS.md` between marker comments
   (`make status`): identity, build number, history, queue and code size, plus the open-issue list
   grouped by the tracker's own `[tag]` on each title. The prose judgement
   ("content-complete, release-incomplete") stays hand-written, because that is the part which does not
   rot. `--check` verifies the page's stamp offline: its sha must exist in this repository and its build
   number must be that sha's commit count, so a copied figure fails the gate without needing `gh`.
   Freshness is deliberately *not* asserted — sibling lanes land every few minutes, so a stale-stamp
   gate would be red permanently and would be ignored. The queue grouping is the tracker's tag rather
   than a judgement of the script's: the maintainer's areas (feel, hygiene, evidence, hardware) are an
   argument, and an argument belongs in prose.
6. **Repairs the corpus needed to be true**: the 6 missing INDEX rows (filled from each record's own
   `Created`/`Owner` fields), the dead links, the two false supersede banners, the retired gitflow
   claims in `docs/project/CONTEXT.md` (it described `feature/* → develop → master` and "protected
   branches: develop, main, master" long after #1349 retired that line and after rulesets turned out to
   be unenforceable on this plan), and `docs/pipeline/` as the home for the parked sweep verdicts.

## Tasks

- [x] `docs/README.md` rewritten as the entry point (89 documents named, 3 corpora indexed)
- [x] A status marker on all 88 live documents; 2 supersede banners kept and 2 false ones removed
- [x] `scripts/check-doc-index.py` + `tests/unit/check_doc_index_selftest.sh` (9 cases)
- [x] `scripts/doc-status.py` + `make status` + `make check-docs`; wired into both local lanes
- [x] `STATUS.md`: generated figures, prose judgement kept, appendix rewritten to describe the method
- [x] Dead links fixed; root `verdict*.md` moved to `docs/pipeline/` with an index
- [x] 6 missing `docs/changes/INDEX.md` rows restored
- [x] `docs/project/WORKFLOWS.md`, `CONTEXT.md` and `AGENTS.md` updated

## Verification

- [x] `python3 scripts/check-doc-index.py` — clean on the branch (89 reachable)
- [x] Each rule driven to failure: unreachable, unmarked, unindexed, broken link, undiscoverable
      (`tests/unit/check_doc_index_selftest.sh`, 9 cases, plus the same mutations run by hand against
      this tree and reverted)
- [x] `python3 scripts/doc-status.py --check` — passes; fails on an unknown sha and on a build number
      that contradicts its sha (both mutated by hand and reverted)
- [x] `bash scripts/check-context.sh`, `make -C tests/unit check-hook-fast-lane`,
      `check-ci-parity`, `check-conflict-markers` — pass
- [x] `make pre-merge-check`

## Context sync

- [x] Yes — updated:
  - [x] `docs/project/CONTEXT.md` (branching/integration-line claims corrected; key docs list)
  - [x] `docs/project/WORKFLOWS.md` (new Documentation section: `make status`, `make check-docs`)
  - [x] `docs/README.md` (the entry point itself)
  - [x] `AGENTS.md` (See also: documentation map and status page)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

**The check bit on `main`'s own drift while this branch was open.** Merging current `main` in brought
five documents it had added since the branch was cut: `docs/ORIENTATION-v1.6.md` (no marker, named by no
index) and four audits missing from `docs/audit/README.md` (`FEEL-GAPS-CROSSCHECK-2026-09-07`,
`PERF-RESEARCH-2026-09-07`, `PSP12-REAL-HW-Bench-SKETCH`, `S90-POST-V1.5-CODE-HEALTH-AUDIT`). The corpus
check failed on all five before the merge commit existed. Both are repaired here. On a mainline that lands
every few minutes, that is the check earning its place rather than a hypothetical about one.

**Why the figures are generated rather than refreshed.** Refreshing a number resets the clock; the
page then drifts again for exactly the same reason. The generated block can only be written by the
command that derives it, and the offline stamp check makes a hand-edited sha or build number fail.

**What is deliberately not enforced.** Two classes are parked rather than gated, because gating them
today would go red on state this change did not create:

- **Dead repo paths inside prose.** Scanning live documents for backticked `src/`, `scripts/`,
  `tests/` and `assets/` paths finds 42 that resolve to nothing — e.g. `src/ingame.c` (gone),
  `src/game.h`, `src/joker_run_table.c`, `assets/textures/` (retired). They are spread across the
  screen specs, so repairing them is an audit of its own; filed as #1563 rather than smuggled into
  this change. The check covers markdown *links* now, which is the class that misleads a reader
  with a click.
- **Dated records are exempt from link checking.** A record names the paths that existed when it was
  written; that a path later moved is not a defect in the record. Without the exemption, any deletion
  would turn the gate red on unrelated commits.

**Known limit of the marker.** A marker states a document's *class*, not that its contents were
re-verified. The entry point says so in as many words rather than implying a freshness the repository
cannot prove.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
