---
type: doc
status: in-progress
area: project
tags: [rename,release]
---

# CHG-2920-rename-pspalatro

Issue: https://github.com/scotthawes/PSP-latro/issues/2920

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

The project has been called **PSPalatro** in its releases, its artwork and its notices
(`NOTICE`, `Makefile`, the EBOOT title) and **PSP-latro** in 121 live files: source
comments, docs, scripts, configs and every GitHub slug reference. A first public commit
is the last moment the two can disagree cheaply.

## Approach

Rename the branding in live files only, and protect the things that are not branding:

| Kept as-is | Why |
|---|---|
| `scotthawes/PSP-latro` in docs, hooks, scripts | the private repo's slug; the public repository is meant to take `PSPalatro` (#2613), and renaming the private one first would take the name the public one needs |
| `<local>/projects/psp-latro`, `PSP-latro-1`, `PSP-latro-clean`, the worktree ignore rules | real checkout directories, not being moved |
| `docs/changes/`, `docs/audit/`, `docs/archive/` | dated records describe the tree as it was; the corpus's own rule exempts them |
| `PSPALATRO` as a legacy save path or DISC_ID | a technical identifier, not a name |

## Tasks

- 85 live files renamed `PSP-latro` → `PSPalatro`, `psp-latro-dev` → `pspalatro-dev`
  (the Docker image in `.devcontainer/`).
- Source changes are comments and log strings only; no behaviour moved.

## Verification

- [x] `git grep PSP-latro` over live files returns only slug and checkout paths
- [x] `check-doc-index.py` — 162 documents, every link resolves
- [x] `scripts/check-context.sh` — all references valid
- [x] `scripts/check-no-game-assets.sh` — none game-derived
- [x] `make edit-gate` — build ok, 37 suites pass; exit 3 is the named coverage gap for
      five non-code paths (`.devcontainer/`, `.luacheckrc`, `.stylua.toml`)
- [ ] Visual verification — the EBOOT title already read PSPalatro, so no rendered
      surface changes

## Context sync

- [x] No — change is internal, no context update needed

## Notes

The private repository keeps the `PSP-latro` slug on purpose. The public repository owns
the name `PSPalatro`; taking it early would leave the flip with nothing to publish *as*.

## See Also

- [[docs/project/flip-runbook|The flip runbook]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
