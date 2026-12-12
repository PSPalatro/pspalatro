---
type: change
status: archived
area: project
tags: [chg, disc,id,guard]
created: |
---

# CHG-1316-disc-id-guard

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

Two things were wrong with per-worktree save isolation, and neither was detectable.

**1. The rule was leaking.** DISC_ID derives from the branch name by stripping non-alphanumerics,
lowercasing and capping at 9 characters (#1314). The cap is lossy exactly where it matters:
`hermes/<dispatch>`, `hermes/<dispatch>`, `hermes/<dispatch>` and
`hermes/<dispatch>` all sanitize to `hermeshermes…`, so **every Hermes worktree resolved to
the same DISC_ID** — one SAVEDATA directory shared by all of them, which is the exact collision the
scheme exists to prevent (#1302). Hermes worktrees are how this project runs parallel sessions, so
the leak sat on the main path. `issue/1273-generic-coverage` and `…-coverage-dev` collided the same
way.

**2. Nothing asserted any of it.** #1316's third proposal was "a build-time assertion / test that
two concurrent worktrees resolve to different DISC_ID values, so this cannot regress". Until now the
only protection was that the scheme had been chosen in a merge.

The reconciliation itself — main's auto-derivation wins, and `src/save.c`'s hardcoded
`ms0:/PSP/SAVEDATA/PSPALATRO/` (which had made the per-worktree ID *dead on the save path*) now
includes `save.h` — landed with CHG-1315 (#1365).

## Approach

- **`Makefile`** — the derivation becomes a function of `DISC_BRANCH` instead of the live checkout,
  and the slug gains a `-<last token, ≤6 chars>` suffix when the branch name is longer than the
  9-char cap. That suffix is what separates the hex-suffixed families
  (`PSPALATRO-hermesher-0982fb` vs `-a884c9`). Names within the cap are untouched
  (`UPPER` → `PSPALATRO-upper`, `feature/x` → `PSPALATRO-featurex`) and the shared lines keep the
  bare `PSPALATRO`. Two test seams: `make disc-id` prints the value, `make disc-id-wiring` prints
  both consumers (SFOFLAGS and CFLAGS).
- **`scripts/check-disc-id-isolation.sh` (new)** — asserts: the shared lines keep the bare ID;
  known concurrent branches (both collision families included) resolve apart; the format stays
  filesystem-safe; an explicit `DISC_ID=` override still wins; both consumers carry the derived
  value, not just the variable; `src/save.c` includes `save.h` and hardcodes no SAVEDATA path; and
  repo-aware, that no two branches which actually exist (remote feature branches + worktree
  branches) share an ID. No worktrees, no emulator, no build — the Makefile's own rule is evaluated
  through `DISC_BRANCH=`.
- **`scripts/pre-merge-check.sh`** — wired as step 0e, fail-closed.

Deliberately **not** asserted: a maximum ID length. The auto-derived IDs already exceed the SDK's
9-char convention (shipped EBOOTs carry 19 chars — read back from `PARAM.SFO`), and whether a real
PSP accepts a SAVEDATA directory name that long is untested. That question belongs to the hardware
bench (#1063, #1270), not to a guess encoded as a test.

## Tasks

- [x] Makefile: testable derivation, the collision fix, test seams
- [x] guard script + pre-merge wiring
- [x] proven green and proven able to fail (three tamper probes)
- [x] change-record gate + context check

## Verification

- **guard as-is**: rc=0, every check ok (`✅ DISC_ID isolation holds`) — including
  `no two concurrent branches share a DISC_ID`, which *failed before the slug fix* with
  `PSPALATRO-hermesher … PSPALATRO-issue1273`: the two concrete collisions this change removes.
- **no change for names within the cap**: `UPPER`, `feature/x` and the three shared lines return
  exactly what `main` returned before this branch.
- **tamper probes** (each applied, run, reverted — run against a *committed* tree so the revert
  could not eat uncommitted work):
  - `src/save.c` given a hardcoded `ms0:/PSP/SAVEDATA/PSPALATRO/` again → rc=1, naming the
    hardcoded path;
  - `main` removed from `_SHARED_DISC_BRANCHES` → rc=1;
  - `CFLAGS += -DDISC_ID=…` removed → rc=1, naming the save path.
- **`PARAM.SFO` read-back**: two shipped EBOOTs (`PSPalatro-PSP-latro-1-goldenreadme-1358`,
  `PSPalatro-PSP-latro-reconcile-1315`) carry `DISC_ID=PSPALATRO-issue1358` / `-issue1315` — 19
  characters, intact — so the longer derived IDs are not a new class of risk.
- `bash -n` on both scripts; `scripts/check-chg-record.sh` rc=0; `scripts/check-context.sh` rc=0.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `.opencode/agents/context/<role>.md` (if file ownership changed)
  - [ ] `.opencode/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `.opencode/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] The rule's own documentation — the `Makefile` comment block above the derivation, which had
    claimed a 9-char uppercase convention the auto-derived IDs do not follow
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- **Behaviour change to be aware of**: DISC_IDs for branches longer than 9 alphanumerics change
  (`PSPALATRO-issue1316` → `PSPALATRO-issue1316-guard`), so those worktrees start with a fresh
  SAVEDATA directory; their previous dev saves stay on disk under the old name. That is the price of
  distinctness — the alternative was every Hermes worktree sharing one save directory.
- The suffix is `-<last token, ≤6>` rather than a hash on purpose: no platform-specific hashing
  inside a Makefile that runs on both macOS and Linux, it stays readable (`-guard`, `-0982fb`), and
  for hex-suffixed families it carries the distinguishing part.
- Mid-lane, the Makefile and `pre-merge-check.sh` edits were lost to a `git checkout -- <file>` used
  as a "revert" while they were still uncommitted. Re-applied from the patch record; the tamper
  probes now only run against a committed tree.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
