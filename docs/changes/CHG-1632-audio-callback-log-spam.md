---
type: change
status: archived
area: project
tags: [chg, audio,callback,log,spam]
created: |
---

# CHG-1632-audio-callback-log-spam

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |
| Issue | #1632 |

## Context

`audio_callback()` wrote a debug line on nearly every callback, in release as well as debug builds: #1074's "log once" guard (`if (!length_logged || length != AUDIO_BUFFER_SIZE)`) never engages because `length` differs from `AUDIO_BUFFER_SIZE` on every callback. Measured by the worker that fixed it, base `8a33d199`:

- gprof (unity `-O0 -g -pg`, audio ON, 20 s headless): `audio_callback` self `0.00 s` (0.01 %), and **all** of its 11.5 % inclusive time is `debug_log_event`.
- release (`-Ofast`), audio ON: `audio_callback_len` 899 lines vs 455 `frame_end` lines.
- its own re-measurement after the fix: 1 `audio_callback_len` line against 1430 `frame_end` lines.

The work arrived as a **dispatched worker's local-only commit**: card `t_ce29982b` completed `done` with no result payload, its branch never pushed, no PR, and no issue of its own — the same unlanded-completion shape as #1549, recovered the same way. The card was a standalone finding (its history issues #1062 and #1074 are closed), so this issue exists to carry the record.

## Approach

Land the worker's commit unchanged: `c346e52f` *"callback length is a frame count — fill length*4 bytes, log once per value (PSP-49 #1074)"*, fetched into a branch cut from the current `main` and merged with no conflicts. Its substance:

- the callback length is a **frame count**, so the fill is `length * 4` bytes;
- the log fires **once per distinct length value**, not once per callback — which is what the guard always meant;
- `scripts/bench-log-report.py`, `docs/qa/bench-log-template.md`, `docs/qa/hardware-bench.md` and `CHG-1063-bench-kit.md` corrected, since they had recorded the old behaviour.

No new code beyond that: this record is the landing, the re-verification, and the provenance.

## Tasks

- [x] Recover the unlanded commit (`c346e52f`) into a branch cut from `main`
- [x] Gate it on the build that can actually see `src/audio.c`
- [x] Its own issue and record, so the card's history points somewhere
- [ ] The by-ear listen — **outstanding, and named rather than assumed**: the worker recorded that it accepted the audible half on the table/spec argument, and this landing does not add a listening check

## Verification

- **PSP build** — `make -j8` → rc 0, `EBOOT PSPalatro v2796_ac5a9721`. This is the gate that matters here: as `CHG-1549-chip-popup-chips2.md` records, **no host suite compiles `src/audio.c`**, so a green `make test` says nothing about this change and the PC-side build is what catches it.
- **Fast lane** — `scripts/pre-commit-checks.sh`: `check-chg-record`, `check-conflict-markers`, `check-context`, `check-tex-manifest`, `check-doc-index`, `doc-status --check` all pass.
- **Host suite** — `make test`: `All suites passed`, exit 0 (it exercises the shell gates; it does not compile the changed file).
- **Merge** — `tmp-audio` merged into a branch cut from `main` with **no conflicts**; the only files it touches are `src/audio.c`, the bench script and the bench docs.
- **The worker's own measurements** are reproduced above as context, not as this landing's evidence: the 899 → 1 line collapse is its re-measurement, and the acceptance check for the fix is that the line count tracks *distinct* lengths, which the record does not claim to have re-run (the profile artifacts are gitignored in that worker's worktree).

## Context sync

- [x] No `docs/project/*` or `AGENTS.md` change: no command, path or ownership moved
- [x] The bench documents the change fixes were corrected by the worker's own commit
- [x] `docs/changes/INDEX.md` row added by this branch

## Notes

- Third card tonight completed with its work still inside one checkout (#1549 recovered, this one, and the pattern is filed on the board cards). The recovery is cheap — fetch the branch from the checkout that holds it, cut from `main`, merge, re-gate — but it is *manual*, and each one is only found by checking cards that show `(no result)`. If completions keep arriving without a result payload, the sweeper should be a script, not a habit.
- The gap this issue's own acceptance turns on is the same one #1549 recorded: `src/audio.c` has no host test, so its correctness rests on the PSP build plus review. Anything in that file is invisible to `make test`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
