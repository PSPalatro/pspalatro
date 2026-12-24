---
type: doc
status: done
area: project
tags: [steering, docs]
---

# CHG-2595-agents-classifier

Issue: https://github.com/scotthawes/PSP-Latro/issues/2595

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

`AGENTS.md` is loaded on every agent turn. Two optional tool sections
(`## JEV Classification (TypeSafe)` and `## Unified Classifier (Laya + JEV)`)
occupied ~80 lines with API keys, latency/cost tables, a Python SDK snippet and
CLI examples that no gate or porting workflow depends on. The same information
already lives in the indexed references `docs/classifier.md` and
`docs/jev-integration.md`.

## Approach

- Delete both classifier sections from `AGENTS.md`.
- Add one pointer under `## See also`: optional crash/error/parity classifiers
  (Laya/JEV) are documented in `docs/classifier.md` and
  `docs/jev-integration.md`.
- Leave gate, claim, closure, versioning, porting and workflow sections
  untouched.
- Precondition checked: no hook or gate requires `scripts/classifier.py`;
  `scripts/build-with-log.sh` only invokes the optional JEV error helper when
  `TYPESAFE_API_KEY` is present.

## Tasks

- [x] Removed the two classifier sections from `AGENTS.md`.
- [x] Added the single docs pointer line.
- [x] Added plan `docs/plans/2595-agents-classifier.md` and docs/README row.

## Verification

- [x] `wc -l AGENTS.md` — 247 lines (down 79 from 326)
- [x] `grep classifier AGENTS.md` reaches both docs references
- [x] `check-chg-record`, `check-doc-index`, `check-context`
- [x] `edit-gate --base origin/main --budget 300`

## Context sync

- [x] Yes — `AGENTS.md` steering shortened; references remain reachable via
  `docs/README.md`.

## Notes

The removed sections were reference, not navigation: keeping full API snippets
in the always-loaded steering file violated the pointer rule. Future classifier
detail belongs in the existing docs, not back in AGENTS.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
