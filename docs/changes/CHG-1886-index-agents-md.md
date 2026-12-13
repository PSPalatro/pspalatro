---
type: chore
status: done
area: docs
tags: [docs, gate]
---

# CHG-1886-index-agents-md

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

`AGENTS.md` is the file every agent reads first, and it is dense with backticked
repo paths — `scripts/issue-lease.sh`, `docs/STATUS.md`, `make pre-merge-check`,
`src/` and `tests/`. None of it was covered by a gate, because `AGENTS.md` is not
reachable from `docs/README.md`, and an unindexed document is one the corpus check
does not read. A path in it could rot indefinitely and nothing would say so.

This is the one live finding left from the repository-health plan (#1895): of six
findings, F1 (research/ moved out), F2 (markdown table gate), F3 (CI), F4a
("docs/ is canonical") and F5 (`CLAUDE.md`) have all landed. Only F4b — index
`AGENTS.md` so the gate checks its paths — remained, and it is this.

## Approach

One row in the `docs/README.md` table:

```markdown
| [`AGENTS.md`](../AGENTS.md) | Agent instructions: roles, delegation, tooling, and the claim/lease and mainline rules |
```

`AGENTS.md` sits above `docs/`, so the link is `../AGENTS.md`. That is the whole
change — no edit to `AGENTS.md` itself.

`check-doc-index.py` walks every document reachable from `docs/README.md` and
resolves each backticked repo path in it, so the 60-odd paths in `AGENTS.md` join
the same population the rest of the corpus is already held to. The corpus total
goes 124 → **125 documents**.

## Tasks

- [x] Add the `AGENTS.md` row to `docs/README.md`
- [x] Gate passes on the widened corpus (125 documents)
- [x] Control: a dead backticked path planted in `AGENTS.md` turns the gate red
- [x] `AGENTS.md` itself unmodified

## Verification

- [x] Build passes — docs-only change; no build impact
- [x] Tests pass — `make -C tests/unit run` rc=0, 88 suites; doc-index self-test green

- [x] Visual verification — not a UI change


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

**The control is the point.** A green gate on a newly indexed document proves
nothing — a checker that never reads the file is green too. Planting a dead path
in `AGENTS.md` and confirming rc=1, then restoring and confirming rc=0, is what
shows the row took effect.

**Measured:** corpus 124 → 125 documents; every backticked repo path resolves.

**From #1895's plan.** The plan's own summary line described the repo as having
"the unindexed `research/` corpus, no CI, two defects in `AGENTS.md`" — all three
were false by the time it was reviewed. Five of its six findings had landed by
other routes (#1897, #1992, `ci.yml`, the AGENTS.md canonicality note, and
`CLAUDE.md`). A plan that is 0-of-21 on its checkboxes and 5-of-6 on its findings
is a status document, not a work queue.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
