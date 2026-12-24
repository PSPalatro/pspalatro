---
type: doc
status: done
area: tooling
tags: [edit-gate, tests, mainline]
---

# CHG-2588-edit-gate-base

Issue: https://github.com/scotthawes/PSP-Latro/issues/2588

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

`edit-gate.sh` resolves its base through the shared mainline resolver, but no
fixture pinned that behaviour. Its historical bug was a **false pass**:
`mainline_resolve` did not exist, the failure was swallowed, `BASE` stayed
empty, and a clean commit-bearing branch with pending commits reported
`nothing to prove`. #2588 asks for the three resolution cases to be executable.

## Approach

Add `tests/unit/check_edit_gate_base.sh` + `checks/edit-gate-base.mk` driving
the shipped `edit-gate.sh` in a synthetic git repo (shared resolver, minimal
path map, no emulator/network):
- no integration ref → exit 2 and names `git fetch github`;
- `refs/heads/github/main` shadowing `refs/remotes/github/main` → exit 2 and
  names the shadow;
- delete the shadow: clean topic branch with one commit → exit 0, prints
  `base: refs/remotes/github/main`, `paths: 1`, and never "nothing to prove".

## Tasks

- [x] Added `check-edit-gate-base` fixture and fragment.
- [x] Added plan `docs/plans/2588-edit-gate-base.md` and docs/README row.

## Verification

- [x] `make -C tests/unit check-edit-gate-base` — 4 passed, 0 failed
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`

## Context sync

- [x] No — test-only pin of existing gate behaviour.

## Notes

No production code change: #2587 already fixed `edit-gate.sh`'s resolver call
and refusal paths; this locks the acceptance cases so the false pass cannot
return.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
