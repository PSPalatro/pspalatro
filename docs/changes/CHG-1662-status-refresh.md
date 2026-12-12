---
type: change
status: archived
area: project
tags: [chg, status,refresh]
created: |
---

# CHG-1662-status-refresh

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

`docs/STATUS.md` is the generated one-pager a reader is pointed at for "where the port stands". Its
figures block was generated at `8a33d199` (build `v2699`) and nothing regenerates it on its own:
`scripts/doc-status.py --check` verifies the stamp is internally *consistent* — the build number
matches the commit, the block is present, no hand-typed figures — and says nothing about whether it
is *current*. So the page aged silently while the tree moved.

It was measured: one working session added a dozen merges, taking the line from `8a33d199` to
`561487e8` — 162 commits, 86 merges, 49 merged PRs, and ~2k lines of new C in `src/`.

## Approach

Regenerate, do not hand-edit. The figures live between marker comments that `make status`
(`scripts/doc-status.py`) rewrites wholesale, so the only correct change is to run it.

Deliberately *not* done:

- No hand-tuned figures or rounded numbers — the block is generated output and any manual value would
  be a number that drifts again with nothing watching it.
- No change to the checker. Asserting *freshness* in `--check` is a separate decision and was
  rejected earlier: sibling lanes merge every few minutes, so a freshness gate would be permanently
  red and then ignored — the failure mode that kills a gate outright. Currency comes from
  regeneration, which is what this change is.

## Tasks

- [x] Regenerate the figures block (`make status`)
- [x] Record the change and index it (`docs/changes/INDEX.md`)
- [x] `python3 scripts/doc-status.py --check` stays green
- [x] `make check-docs` stays green

## Verification

Docs-only change: no C is touched, so a build and the host suite are not the evidence here.

- [x] `make status` — rewrote 2 generated block(s) in `docs/STATUS.md`
- [x] `python3 scripts/doc-status.py --check` — `status page ok: stamped at build v2875, block present, no hand-typed figures`
- [x] `make check-docs` — corpus check green (every record named by its index, every link resolves)
- [x] `git diff --numstat github/main -- docs/STATUS.md` — 10 insertions, 11 deletions, all of
      them inside the generated block; the page's prose is untouched

Figures moved as measured: build `v2699` → `v2875`, history 2699 → 2875 commits, merges 816 → 908,
merged PRs 683 → 737, `src/` 52k → 54k lines, `tests/` 29k → 32k, shell 7k → 10k, docs 37k → 44k.

The block was regenerated twice: once when the lane opened (`v2861`) and again after the rebase onto
current `main` (`v2875`), because the stamp is the commit count of the tree being built and rebasing
changes it. A generated page moves under an open lane — refreshing it after the last rebase is what
makes the landed numbers true of the commit they land as, not of the base it was written against.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
