---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2659-tracker-agents-layout

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-03 |
| Last updated | 2026-12-03 |
| Owner | build agent |

## Context

The engineering-skills setup moved to the v1.3.2 layout: the tracker config lives at
`docs/agents/issue-tracker.md` with `triage-labels.md` and `domain.md` beside it, and agent
instructions carry an `## Agent skills` block. This repo still had the pre-v1.3.2
`docs/issue-tracker.md` and an `## Issue tracker (Matt Pocock workflow)` section pointing at it.

The file is not a stock template copy: it carries the external-PR rule, the sub-issue and blocking
`gh api` recipes, the wayfinder operations and the provenance line, none of which the seed
template has. Moving it without a record would lose the only statement of those rules, and leaving
both paths in place gives readers two documents that disagree the moment either is edited.

## Approach

- `git mv docs/issue-tracker.md docs/agents/issue-tracker.md`, then restructure it against the
  seed template: `Repo:` line at the top, conventions, the external-PR rule as the
  "PRs as a request surface: no" flag, the existing `gh`/`gh api` operations, wayfinding, and
  `## Tracker provenance` with the version read from `gh --version`, not recalled.
- **Keep the pre-rename label strings.** The tracker uses `ready-for-agent` / `ready-for-human`
  on 40+ issues, the wayfinder map and the triage scripts. `docs/agents/triage-labels.md` maps the
  new role names (`ready-to-build`, `needs-decision`) onto them, so no issue is relabelled and no
  duplicate label is created.
- **Single-context domain docs**, written without a question: `GLOSSARY.md` and `docs/adr/` already
  exist and there is no monorepo signal, so there is no `GLOSSARY-MAP.md` to add.
- `AGENTS.md` carries the `## Agent skills` block. `CLAUDE.md` is deliberately left alone: it is a
  pointer to `AGENTS.md` and says so, and a second copy of instructions is the failure #1897 was.
- References follow the move: the `docs/public/issue-tracker.md` link, `tracker-migration.md`,
  the `check-public-tracker.py` docstring, and the `docs/README.md` index (three rows).
- `docs/issue-tracker.md` joins `ABSENT` in `check-doc-index.py` as a moved name, so the two public
  documents that name the *public* repo's path are allowed to and have to read as absent.

## Tasks

- Move the tracker doc and restructure it to the template, keeping the repo-specific sections.
- Write `docs/agents/triage-labels.md` and `docs/agents/domain.md`.
- Add the `## Agent skills` block to `AGENTS.md`; leave `CLAUDE.md` as the pointer it is.
- Re-point the four references and index the three new documents.
- Allow-list the moved path in `check-doc-index.py`; run the doc gates and the acceptance gate.

## Verification

- [x] `check-doc-index`: 155 documents reachable, all marked, every link and repo path resolves
- [x] `check-docs-portable`: no local path, session id or agent handle under `docs/`
- [x] `doc-status --check`: status page stamped and inside its drift bound
- [x] `check-public-tracker`: the public draft still names no private-only operation
- [x] `check-context`: all `AGENTS.md` references resolve
- [x] Skill acceptance gate: `docs/agents/issue-tracker.md` exists, carries `- gh version: 2.101.0
      (2026-09-15)`, `AGENTS.md` names it, and the label vocabulary answers
- [x] No build or emulator run: docs and the doc checker only, no source touched

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [x] `docs/project/REFERENCES.md` — not needed: it indexes architecture and type references, not
        agent tooling; `docs/README.md` is where documents are indexed, and it was updated
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

The two public documents name the *public* repository's `docs/issue-tracker.md`, which does not
exist in this tree. Both sentences now say the path is absent here, and the name is allow-listed as
moved, so a reader can tell the public path from the private one that moved to `docs/agents/`.

Alternative considered and rejected: writing fresh `docs/agents/` files and leaving the legacy
document in place. It keeps history untouched but leaves two tracker documents, which is the drift
this repo has already paid for once.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
