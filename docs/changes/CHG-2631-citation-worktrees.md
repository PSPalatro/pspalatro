---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2631-citation-worktrees

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-11-29 |
| Last updated | 2026-11-29 |
| Owner | build agent |

## Context

`tools/audit_citations.py::iter_md` pruned `.git`, `build` and `node_modules`, but not `.worktrees`.
Every sibling checkout under `<repo>/.worktrees/` carries a copy of `docs/`, so the freshness gate
scanned them and judged their citations against **this** checkout's `src/`. A stale research worktree
therefore contributed drift that belongs to another tree:

```
new drift: .worktrees/research-provenance/docs/changes/INDEX.md|game_data.c:279|max_targets
```

The layout is the repo's own recommendation, so the gate failed in the primary checkout for anyone who
follows the docs — and `make -C tests/unit run` only runs there.

## Approach

- Prune `.worktrees` in `iter_md`, beside the three directories already pruned, with the reason in a
  comment so it is not removed as an unexplained name.
- Assert both directions in `check_citation_freshness.sh`: a `.md` under `.worktrees/` is **not**
  yielded by `iter_md`, and a `.md` under `docs/` **is** — so a future prune that is too broad fails
  as loudly as one that is too narrow.

## Tasks

- Add `.worktrees` to the prune list in `iter_md`.
- Add the two-direction assertion to `check_citation_freshness.sh`.
- Re-run the freshness gate in the primary checkout, where the false drift appeared.

## Verification

- [x] `check-citation-freshness` passes in the primary checkout (2 drifted, both baselined)
- [x] The new assertion passes: `.worktrees` skipped, `docs/` still scanned
- [x] `make edit-gate` rc 0
- [ ] Landing gate not run: no `src/` change

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
