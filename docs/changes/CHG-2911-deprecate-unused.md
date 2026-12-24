---
type: doc
status: in-progress
area: project
tags: [cleanup,release,deps]
---

# CHG-2911-deprecate-unused

Issue: https://github.com/scotthawes/PSP-latro/issues/2911

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

Before the public snapshot is cut, the tree should not carry objects nothing uses. The
public export makes them visible rather than harmful — it is the private tree's readers
who pay for them — but a first public commit is the wrong place to discover that half
the root directory is process residue.

## Approach

Measured, then judged. A reference graph over all 1,909 tracked paths listed every file
whose path, basename or stem appears in no other tracked file (188 candidates), which
was then checked by hand against the Makefile, the hooks, the gates and the docs,
because the graph cannot see a wildcard, a `#include` through the unity build, or a
directory-level rule.

## Removed

| Path | Why |
|---|---|
| `probe_hold.cjs` | one-off hold-primitive probe; only its own change record names it |
| `boards/project-board.md` | kanban remnant; zero inbound references |
| `build-qa/.makeflags` | stray file from a build directory; one historical mention |
| `.opencode/plans/1526-recovery-state.md` | dead recovery plan; zero inbound references |
| `daily/2026-09-20.md` | single abandoned note, three months old |
| `templates/daily-note.md` | the template for that abandoned workflow |
| `tools/advance-regression.sh` | issue-tracker automation for the retired multica platform |
| `tools/triage-clarity.sh` | same platform, same retirement |
| `tools/build-and-launch.sh` | duplicates `make run`; zero references |
| `tests/visual/test_card_render/card_render_test.exp` | an export list that Makefile does not use |

`scripts/check-tracked-ignored.sh` quoted the daily note as a live example of a tracked
path under an ignore rule; the comment now records that the file was removed by this
sweep instead of quoting a path that no longer exists.

## Kept, and why

| Path | Reason |
|---|---|
| `openspec/` | the spec corpus `docs/project/REFERENCES.md` sends readers to |
| `.maestro/` | playbooks invoked by `scripts/maestro-complete.sh` and `maestro-triage.sh` |
| `semgrep-rules/` | run by `.githooks/pre-commit`, CI and `scripts/semgrep-check.sh` |
| `sprite_poc/` | cited by `PROVENANCE.md` as the sprite POC's origin |
| `.devcontainer/`, remaining `templates/` | developer scaffolding, referenced by nobody and needed by a person |

## Deferred

The multica integration is still threaded through live scripts —
`scripts/verify-loop.sh:259` (behind a `command -v multica` guard, so inert),
`scripts/workflow/pre-work.sh:26`, and hardcoded `<local>/tmp/multica-task-…` log paths in
`tests/integration/save_states/capture_stage.sh` and `verify_state.sh`. Removing it
changes scripts that are used, so it wants its own change and its own record.

## Verification

- [x] `scripts/check-no-game-assets.sh` — 1,899 paths, none game-derived
- [x] `python3 scripts/check-doc-index.py` — corpus green after the removals
- [x] `python3 tools/export_public_tree.py` — no unclassified path, no broken live link
- [x] Build passes (`make edit-gate` — build ok; exit 3 is the coverage gap for the six
      deleted process files, which no host suite can link — they are deletions, not
      unproven sources)
- [ ] Visual verification — N/A, no rendered surface changed

## Context sync

- [x] No — change is internal, no context update needed

## Notes

Ten files, 34 KB of tracked content. The value is not the bytes: it is that every
remaining root-level directory now has a reader, which is what makes the first public
commit legible.

## See Also

- [[docs/project/flip-runbook|The flip runbook]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
