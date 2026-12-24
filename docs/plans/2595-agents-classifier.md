---
type: doc
status: done
area: project
tags: [steering, docs]
---

# Plan: #2595 — move classifier reference out of AGENTS.md

**Current** — implemented for #2595; once landed it is the record of the decision.
**Issue:** [#2595](https://github.com/scotthawes/PSP-Latro/issues/2595)

## Problem

`AGENTS.md` spent ~80 always-loaded lines on optional JEV/TypeSafe/Laya
classifier API examples and a Python SDK snippet. No gate or workflow depends
on them; the detailed references already live in `docs/classifier.md` and
`docs/jev-integration.md`.

## Fix

- Remove `## JEV Classification (TypeSafe)` and `## Unified Classifier (Laya +
  JEV)` from `AGENTS.md`.
- Add one line under `## See also` pointing at `docs/classifier.md` and
  `docs/jev-integration.md` for optional crash/error/parity classification.
- Keep gate, claim, closure, versioning, porting and workflow sections intact.
- Verified no hook/gate invokes `scripts/classifier.py` as a required dependency
  (`build-with-log.sh` only calls the optional JEV error helper when
  `TYPESAFE_API_KEY` is set).

## Verification

- `bash scripts/check-chg-record.sh`
- `python3 scripts/check-doc-index.py`
- `bash scripts/check-context.sh`
- `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- `wc -l AGENTS.md` — 247 (down 79 lines); grep for classifier reaches docs

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
