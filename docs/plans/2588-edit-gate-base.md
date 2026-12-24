---
type: doc
status: done
area: tooling
tags: [edit-gate, tests, mainline]
---

# Plan: #2588 — pin edit-gate base resolution

**Current** — implemented for #2588; once landed it is the record of the decision.
**Issue:** [#2588](https://github.com/scotthawes/PSP-Latro/issues/2588)

## Problem

`scripts/gates/edit-gate.sh` resolves its base through the shared mainline
resolver, but no fixture pinned the three behaviours that matter: no
integration ref refuses and names `git fetch github`, a shadowed name refuses
rather than judging through a local branch, and a clean commit-bearing branch
reports its changed paths instead of "no changed paths, nothing to prove".

## Fix

Add `tests/unit/check_edit_gate_base.sh` + `checks/edit-gate-base.mk` driving
the shipped script in a synthetic repo with the shared resolver and a minimal
path map (no emulator, no network):
1. no integration ref → exit 2, message names `git fetch github`;
2. `refs/heads/github/main` beside `refs/remotes/github/main` → exit 2, refusal
   names the shadow;
3. remove the shadow, clean topic branch with one commit → exit 0, prints
   `paths: 1`, names the base ref, and never says nothing to prove.

## Verification

- `make -C tests/unit check-edit-gate-base`
- `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
