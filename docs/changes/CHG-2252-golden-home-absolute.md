---
type: doc
status: done
area: project
tags: [test, harness, hermeticity]
---

# CHG-2252-golden-home-absolute

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

`tests/integration/ppsspp_headless_smoke.sh:149` exported `$HOME_DIR` verbatim, and every Makefile caller passes the relative `build/golden-home` (`GOLDEN_HOME`, Makefile:1162). Any child resolving a `$HOME`-relative path then computed it against its own cwd — on one machine a `python3` wrapper's `$HOME/.local/lib` became `build/golden-home/.local/...`, dyld aborted, and every frame failed as "golden provenance inconsistent", which reads as a corrupt golden rather than a path bug.

## Approach

Canonicalise once at the export site (`mkdir -p`, `cd && pwd`, then export). Still the harness's own directory, so hermeticity is preserved — only the form changes from relative to absolute. No other line changes: every downstream `$HOME` use resolves identically, now cwd-independently.

## Tasks

- [x] Canonicalise `HOME_DIR` before `export HOME`
- [x] Reproduce the defect shape (relative export breaks child resolution) and confirm the fix
- [x] Trace the harness in situ: relative `--home` exports absolute, hermetic dir created, real `~/.config/ppsspp` untouched
- [x] `bash -n` + shellcheck clean; gates green; land via PR

## Verification

- [x] Build passes (`make clean && make`) — n/a, no buildable code touched (harness shell + change record only)
- [x] Tests pass (`make test`) — `bash -n` clean, shellcheck clean, in-situ `bash -x` trace shows the canonicalisation, hermeticity held (see record)
- [ ] Visual verification (if UI change) — n/a, no UI touched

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
