---
type: change
status: active
area: project
tags: [chg, docs, corpus, gate]
created: |
---

# CHG-1700-doc-corpus-drift

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

Every `git push` from every checkout was refused by the #1639 pre-push hook's `check-doc-index`
step: `[FAIL] docs corpus: 132 problem(s)` → `push refused`, on a clean `github/main`
(f18f8788). The refusal was the tree's, not any one lane's — measured here before touching
anything, same 132 and the same breakdown the issue reported:

| Rule | Problems | What the corpus said |
|---|---|---|
| coverage (1) | 22 | `docs/architecture/`, `docs/archive/`, `docs/design/`, `docs/issues/`, `docs/plans/`, `docs/porting/`, `docs/roadmaps/` — documents no index named |
| markers (3) | 30 | documents, and both corpus indexes, leading no line with a status marker |
| corpus coverage (2) | 23 + 2 tallies | `docs/audit/README.md` named 0 of its 16 files; `docs/pipeline/README.md` 0 of its 7 |
| links (4) | 19 | dead relative links, almost all in the entry point |
| dead paths (6) | 36 | backticked `docs/…` paths that resolve to nothing |

Two root causes, both silent because nothing failed on them:

1. **A move that updated no citation.** `103d568e` archived eleven documents into `docs/archive/`;
   the live documents kept the pre-move paths, which is why the entry point's own rows for them
   were broken links *and* why the archived files were unreachable at the same time.
2. **Five documents that described tooling nobody wrote.** `b2a335e`/`dde3e36` added pages whose
   scripts (`lint-docs.sh`, `perf-track.sh`, `gen-api-reference.sh`, `backup-obsidian.sh`,
   `test-smoke.sh`, …) never existed in any commit (`git log --all -- <path>`: zero), including
   GitHub Actions workflows for a CI that `e26c5705` had already retired.

`docs/project/guide.md` carried the same class of defect for a directory (`src/joker/`, which does
not exist — jokers are table rows), which is why `check-context.sh` was red on clean `main` too;
both gates are green after this change.

## Approach

Fix the corpus, not the check. Scoping the hook to changed paths would reopen the hole #1639
closed, and an allow-list entry for a script nobody wrote would put a never-built name into a
curated list that exists to record retirements.

- **Coverage and links** — `docs/README.md`: the eleven archived rows now link `archive/…` (one fix
  for both the broken link and the unreachability), removed the duplicated `mcp-ppsspp-spike` row,
  removed the three `project/{release,security,dependencies}.md` rows deleted with the CI by
  `e26c5705`, and added rows for the thirteen documents no index named.
- **Markers** — a status line under the H1 of each of the 30, classed by what the document is to a
  reader today. The four architecture pages whose frontmatter pushed the marker past the checker's
  12-line margin had their `related:` list inlined (the `effort:` key was dropped — `status: done`
  already says it); no marker is a workaround, each sits within the margin.
- **Corpus indexes** — `docs/audit/README.md` now names all 16 records with what each audits,
  `docs/pipeline/README.md` all 7 verdicts with the PR each records. The Dataview blocks they
  carried listed nothing to a reader without Obsidian.
- **Citations** — 27 repointed, every one a moved file rather than a rename of convenience
  (`docs/texture_pipeline.md` → `docs/archive/texture_pipeline.md`, and the same for the ten
  others). `docs/audit/`, `docs/changes/` and `docs/pipeline/` records were deliberately **not**
  touched: a dated record names the paths that existed when it was written, and the checker exempts
  them for exactly that reason.
- **Five fiction pages reduced to what exists** — `docs/assets/pipeline.md` marked **Superseded**
  (by `docs/ASSETS.md`, the canonical pipeline the Makefile actually runs), `docs/project/quality.md`
  and `docs/testing/scripts.md` rewritten around the checks and scripts that do exist,
  `docs/project/doc-generation.md` around what is actually generated (`scripts/doc-status.py`),
  `docs/performance/tracking.md` and `docs/project/backup.md` marked **Proposed** with a note that
  the tooling was never built. `docs/templates/codegen.md`'s `cp templates/screen.c …` instructions
  named files that are not there (`templates/` holds Obsidian note templates) and were replaced with
  the real shape of a screen and a joker.

Number discipline: no new entry in the checker's `ABSENT` list — a path is pointed at the file that
does the job now, or the line says in prose that it is gone.

## Tasks

- [x] Claim #1700 (lease claim succeeded, `t_436d44d9`)
- [x] Measure the corpus on the merged tree before changing anything (132, matches the issue)
- [x] Index rows, archive links and the removal of the CI-deleted rows in `docs/README.md`
- [x] Status markers for the 30 unmarked documents (frontmatter inlined where it hid the margin)
- [x] Both corpus indexes completed (16 audit records, 7 pipeline verdicts)
- [x] 27 citations repointed at the archived copies
- [x] The five never-built-tooling pages reduced to what exists; `codegen.md` and `guide.md` corrected
- [x] Change record + `docs/changes/INDEX.md` row

## Verification

- [x] `python3 scripts/check-doc-index.py` — **0 problems**, `118 document(s) reachable from
      docs/README.md` (from 132 at `f18f8788`)
- [x] `bash tests/unit/check_doc_index_selftest.sh` — 23 cases, every rule still bites
- [x] `bash scripts/check-context.sh` — green (was red on clean `main` for `src/joker/`)
- [x] `bash scripts/pre-commit-checks.sh` — fast lane
- [x] `bash scripts/check-chg-record.sh` — record ok
- [x] `make test` — **red on `main`, not on this diff**: the suite fails at the link step of
      `test_events_score` (`_game_go_to_next_blind` undefined, from `1a019a49` / #1682), reproduced
      identically on a clean `f18f8788` control tree with no changes applied. Every other suite
      passes. Carded as `t_1e437b82` for the code lane.
- [ ] `make pre-merge-check` clean PSP build **not run**: this lane changes only `docs/**/*.md` and
      `README.md` — no `src/`, no build input, no script — so the clean build and cppcheck assert
      nothing about this diff. Stated, not implied.

## Context sync

- [x] Yes — updated: the corpus is the context. `docs/README.md` (the map), the two corpus indexes,
      and every document whose citations were repointed.

## Notes

**Not verified.** Nothing here was checked against Obsidian: the Dataview blocks in the directory
indexes were left in place beside the new rows, and `related:` was inlined rather than exercised.
The vault renders from the same markdown, so the risk is a table that reads differently in Obsidian,
not a broken document.

**Left alone on purpose.** The dead CI badge on the root `README.md` (`.github/workflows/ci.yml` is
gone) and the `-e ` sed artifacts inside `docs/changes/` and `docs/pipeline/` records — neither is
in this issue's 132, and a corpus record is append-only.

## See Also

- [[docs/README|Documentation Map]]
- [[docs/project/quality|Documentation Quality]]
- [[HOME|Back to Home]]
