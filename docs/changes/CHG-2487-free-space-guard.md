---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2487-free-space-guard

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-20 |
| Last updated | 2026-10-20 |
| Owner | build agent |

## Context

The volume reached 100% mid-run: **492 MB free on 228 GB**. One agent died with
`database or disk is full` after committing a `wip:` — a commit nobody would have kept —
and another died with uncommitted edits and no commit at all, the loss this repository has
already paid for twice (#19, #2441). Nothing noticed. No check asked whether the next
write would land, and a partial write is not a failure any existing gate can see: the
build either succeeds or it does not, and a capture that half-wrote a frame simply reads
as a mismatched pixel.

A run that cannot write must not begin, and a gate must not report green on a tree whose
writes failed.

## Approach

One script, `scripts/check-free-space.sh`, two call sites.

- **One owner for the threshold.** `PSP_LATRO_MIN_FREE_MB`, default **2048** MB, resolved
  in the script that compares against it. The gate and the session path read the exit
  code, never a number of their own, so a threshold change is one edit.
- **The default is a floor, not a target.** Measured here: a clean PSP build writes ~530 MB,
  a golden sweep adds frames on top, and git objects from a session of merges run to tens of
  MB. 2 GiB leaves room for both with headroom; the observed failure was four times under it.
- **Fails closed on a typo.** A non-numeric threshold is exit 2, not a silent `0 MB` — a
  guard that reads a typo as "no space needed" would pass precisely when it is needed.
- **The gate's reading is `could not audit`.** Below the threshold it is not the branch
  that is wrong; it is the run that cannot be trusted. That mapping is data in
  `scripts/lib/verdict.sh` (`check-free-space:1 → could-not-audit`), so the gate reads a
  state rather than a raw exit code (#2462).
- **The session refuses; it does not warn.** `session-start.sh` exits 1 below the
  threshold — the one blocking check in that script — because "reports everything, never
  blocks" is exactly what let two agents start on a full disk.
- **Read-only.** It measures; it never deletes or prunes. Reclaiming space is a decision.

## Tasks

- [x] `scripts/check-free-space.sh` — `--path`, `--quiet`, `--print-threshold`; rc 0/1/2
- [x] Threshold via `PSP_LATRO_MIN_FREE_MB`, documented default 2048
- [x] `check-free-space` target in the root Makefile
- [x] Gate step 0a in `scripts/pre-merge-check.sh`, mapped through `gate_step`
- [x] `check-free-space` cases in `scripts/lib/verdict.sh` (rc 1 → could-not-audit)
- [x] `session-start.sh` runs it and exits 1 below the threshold
- [x] `tests/unit/check_free_space.sh` — refuses far above, passes at 1 MB, default,
      typo, verdict mapping, both call sites, read-only
- [x] `tests/unit/Makefile` rule so `make test` derives the target
- [x] `docs/project/GIT_WORKFLOW.md` section

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification — not applicable (no rendering change)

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
