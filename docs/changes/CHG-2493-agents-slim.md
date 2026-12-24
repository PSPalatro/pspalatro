---
type: doc
status: done
area: project
tags: [docs, agents, workflow]
---

# CHG-2493-agents-slim

Issue: https://github.com/scotthawes/psp-latro/issues/2493

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

`AGENTS.md` had grown to 262 lines of always-loaded context. The archived
71-line slim on `archive/stale-backup-references` was written against an older
248-line file and named retired things (OpenLore, `docs/issue-tracker.md`), so
it could not be landed verbatim. The goal was re-baselined against current main.

## Approach

- Rewrite `AGENTS.md` at **71 lines**, preserving the current rules and replacing
  details with pointers to their owners:
  - delegation/collaboration → `docs/project/collaboration.md`;
  - documentation corpus rules → `docs/README.md`, `scripts/check-doc-index.py`;
  - worktree/claim flow → `scripts/issue-lease.sh --help`,
    `docs/project/GIT_WORKFLOW.md`, `scripts/session-start.sh`;
  - gates and frozen-golden policy → `docs/project/WORKFLOWS.md`, ADR-0005,
    `tests/integration/golden/README.md`;
  - landed/closure/mainline → `scripts/verify-push.sh`,
    `scripts/verify-fix-sha.sh --issue <n>`, `make check-mainline-checkout`,
    `docs/project/GIT_WORKFLOW.md`;
  - versioning → `docs/pspsdk/building.md`, `docs/project/RELEASING.md`, golden README;
  - structure/toolchain/porting/classifiers → `CONTEXT.md`, `WORKFLOWS.md`,
    `docs/porting/lua-to-c-psp.md`, `docs/classifier.md`, `docs/jev-integration.md`.
- Kept the current relevance gate (`Before implementing an issue`) and the
  #2585 frozen-baseline note in the slim so agents do not acquire stale habits
  before opening the docs.

## Tasks

- [x] AGENTS.md materially shorter (262 → 71 lines).
- [x] Every removed section kept concisely or pointed at its owning document/script.
- [x] Pre-Flight claim and Issue Closure point at `scripts/issue-lease.sh` and
      `scripts/verify-fix-sha.sh` rather than restating their rules.
- [x] `make check-docs` and context/doc checks pass.

## Verification

- [x] `wc -l AGENTS.md` → 71
- [x] `python3 scripts/check-doc-index.py`, `bash scripts/check-context.sh`,
      `python3 scripts/check-docs-portable.py`, `python3 scripts/doc-status.py --check`
- [x] `make edit-gate` and landing gate (`--no-pixels`) before handoff.

## Context sync

- [x] `AGENTS.md` itself is the context file updated; no key file or architecture
      ownership changed.

## Notes

The archived slim remained untouched; this is its current-tree replacement.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
