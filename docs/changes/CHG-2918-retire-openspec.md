---
type: doc
status: in-progress
area: project
tags: [cleanup,release,docs]
---

# CHG-2918-retire-openspec

Issue: https://github.com/scotthawes/PSP-latro/issues/2918

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

The directory sweep after #2914/#2916 found two directories with nothing behind them and
one that works but cannot be found.

- **`openspec/specs/`** is OpenLore's output. Its last commit is
  `feat(openlore): install, build analysis index, wire MCP, add spec dates`, 2026-07-18,
  and `docs/project/REFERENCES.md` still told every agent to read those specs before
  implementing in a domain. The UI overhaul, the pause focus fix and the shop work all
  postdate them — a stale artefact kept alive by a doc reference, which is the same
  failure as `.maestro/` in #2914.
- **`templates/`** has no inbound reference at all. The record template that is used is
  `docs/changes/TEMPLATE.md`, scaffolded by `chg-new.sh`.
- **`.devcontainer/`** is a working `ghcr.io/pspdev/pspsdk:latest` image that no doc
  mentions.

## Removed

| Path | Why |
|---|---|
| `openspec/specs/` (10 files) | OpenLore's generated summaries, five months stale, and the tool is retired |
| `templates/` (4 files) | `adr.md`, `doc.md`, `feature.md`, `pr.md` — no reference, duplicated by `docs/changes/TEMPLATE.md` |

## Edited

| Path | Change |
|---|---|
| `docs/project/REFERENCES.md` | the "OpenSpec Specifications" section is gone |
| `tests/gates/path-map.overlay.toml` | the `openspec/` prefix is gone; no tracked file sits under it |
| `CONTRIBUTING.md` | "Getting started" now names the dev container and how to use it |

## Verification

- [x] `check-doc-index.py` — corpus green (162 documents)
- [x] `scripts/check-context.sh` — all references valid
- [x] `scripts/check-no-game-assets.sh` — none game-derived
- [x] `make edit-gate` — build ok; exit 3 for the deleted non-code paths
- [ ] Visual verification — N/A

## Context sync

- [x] No — change is internal, but `REFERENCES.md` (the reference index) is edited, which
      is the context update this change needed

## Notes

`openspec/specs` was the only remaining artefact of a retired tool that a *doc* still
pointed at. Deleting the directory and the pointer together is what stops an agent
reading a five-month-old description of a screen system that has since been rebuilt.

## See Also

- [[docs/project/flip-runbook|The flip runbook]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
