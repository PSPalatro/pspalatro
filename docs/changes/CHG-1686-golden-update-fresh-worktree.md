---
type: change
status: active
area: dev
tags: [chg, golden, fresh-worktree]
created: |
---

# CHG-1686-golden-update-fresh-worktree

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

`make golden-update` could never succeed in a fresh worktree: the
runtime-archive pre-check in `scripts/golden-update.sh` runs **before** the
step that would satisfy it. `GOLDEN_RUNTIME` defaults to the per-worktree
`PSP_GAME_DIR`, which does not exist until `make deploy` creates it — and a
linked worktree does not inherit the primary checkout's gitignored
`Balatro V0.11/game.love` either. Remedy #1 (archive at `LOVE_ARCHIVE`) kept
failing because the check never looked there; only remedy #2 (point at a
shared, already-deployed dir) worked, at the cost of capturing into a runtime
another lane may occupy. Measured in #1686 on a clean worktree.

Ownership note: the board worker that held this issue SIGKilled with no
commits and a clean worktree (lease expired, verified nothing stranded); this
lane adopts it in-session with that note on the issue, spawning no new worker
while host memory is the constraint.

## Approach

Automate the issue's own documented workaround: when the runtime dir lacks the
archive but `LOVE_ARCHIVE` exists, run `make deploy` up front (it creates the
worktree's own runtime dir and copies the archive in as `ARCHIVE_NAME`) and
then proceed. When neither exists, keep exit 2 — with the message now naming
the actual remedy (put a licensed copy at `LOVE_ARCHIVE` and re-run) instead
of sending the reader to satisfy a check about the wrong path.

Not changed: the BUSY guard, the verify-each-anchor loop, exit-code contract
(0/1/2). The smoke script's own `--require-runtime` check stays the backstop;
this pre-check only stops failing on a state the deploy resolves.

## Tasks

- [x] Deploy-up-front branch in `scripts/golden-update.sh` (+ remedy line in the exit-2 message)
- [x] Teeth: nothing-anywhere still exits 2; archive-at-source triggers deploy (see Verification)
- [x] Change record, `check-chg-record.sh`
- [x] `bash -n`, no other files touched

## Verification

- [x] `bash -n scripts/golden-update.sh` — syntax OK
- [x] Control A (GOLDEN_RUNTIME empty dir, LOVE_ARCHIVE absent): exit 2 with
      the ERROR, before any record — still fails closed
- [x] Control B (`make` shim on PATH: `deploy` copies a dummy archive into a
      private runtime, `golden-record` exits 1 fast): script prints the
      deploying line, the shimmed deploy populates the runtime, per-screen
      CANNOT RUN follows from the shim — proving the branch runs deploy rather
      than failing on the pre-check
- [x] `bash scripts/check-chg-record.sh` — record ok
- [x] Full golden re-record NOT run: needs the licensed archive, a toolchain
      build and the emulator, and a sibling holds the single-emulator guard
      (BUSY during this lane). Stated, not implied.

## Context sync

- [x] No — internal dev-tooling change, no context update needed

## Notes

**Not verified.** End-to-end re-record with a real archive and emulator.
Whoever next re-records from a fresh worktree with `LOVE_ARCHIVE` in place
exercises the new branch for real; if `make deploy` fails there (no
toolchain), the exit-2 names the deploy log.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
