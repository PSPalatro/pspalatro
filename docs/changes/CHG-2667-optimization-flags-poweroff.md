---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2667-optimization-flags-poweroff

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-06 |
| Last updated | 2026-12-06 |
| Owner | build agent |

## Context

On 2026-12-03 a deterministic crash was hit at run start on the console, and on 2026-12-06 it
reproduced on every attempt: the game reaches blind selection, the blind is confirmed, and the
console **powers itself off** during the transition into INGAME. It survives in PPSSPP.

The issue's original hypothesis was the 32 MB partition. The first instrumented hardware logs
refuted it: `free_kb 27993` flat up to 16 frames before the crash, and the `total_kb 32768` that
motivated the theory is a literal in `src/debug_log_cats.c:79` (#2680).

The fault then reproduced deterministically under a scripted QA build (WARP BLINDS, CROSS,
IDLE), which made a flag bisect possible on the device. The answer is the compiler flags, not a
specific source line: `-Ofast` is not safe for this tree under psp-gcc 15.2.0.

## Approach

Build the same scripted run with one flag changed at a time, on hardware:

| Build | Result |
|---|---|
| `-O0` | survives the full script, clean HOME exit |
| `-O1` | survives |
| `-O2` (IEEE, SLP on) | **dies**, frame ~139, first INGAME update |
| `-O2 -fno-tree-slp-vectorize` | survives |
| `-Ofast -fno-tree-vectorize -fno-tree-slp-vectorize` | **dies** — so fast-math is a second trigger |
| `-O3 -fno-tree-vectorize -fno-tree-slp-vectorize` | **survives**, clean exit |
| `-Ofast` release (no probes) | dies at frame ~1063 in the menu→blinds transition |

Two independent triggers, both introduced above `-O2`:

1. **SLP (basic-block) vectorisation.** The vectoriser report for the crashing `-O2` build contains
   zero loop vectorisations; every hit is SLP. `-fno-strict-aliasing` changes nothing, so aliasing
   is excluded.
2. **fast-math**, which only `-Ofast` adds. With vectorisation off, `-Ofast` still dies; the same
   flags at `-O3` (IEEE math) survive.

The fix is therefore `-O3` with IEEE math and both vectorisers off:

```
-G0 -O3 -fno-tree-vectorize -fno-tree-slp-vectorize
```

Trade-off: this drops vectorisation and fast-math from the build. O3 scalar optimisation is kept.
The alternative — a per-function `optimize` attribute — was tested first and was **not**
sufficient: `-O2` with SLP off on `audio_update()` survived, but the `-Ofast` release with the same
attribute still died at frame 1063, because the fast-math trigger remained.

The faulty generated instruction is not yet identified. This is a stabilising flag change with a
measured boundary, not a root-cause fix; a follow-up should identify the miscompile (or report it
upstream) so the flags can be relaxed.

## Tasks

- Bisect the optimisation level and feature flags on hardware with the scripted QA run.
- Confirm the surviving configuration with a normal release build and a manual play session.
- Change `CFLAGS` from `-Ofast` to `-O3 -fno-tree-vectorize -fno-tree-slp-vectorize`, with the
  measured table in a comment beside it.
- Update the two documents that quoted `-Ofast` (`AGENTS.md`, `docs/project/CONTEXT.md`).
- Record the finding on #2667 and open a follow-up to identify the compiler-level cause.

## Verification

- [x] `make edit-gate`: build ok (the flag change rebuilds the tree).
- [x] Hardware bisect, one flag per build, scripted run, results in the table above.
- [x] **Release build with the new flags plays a manual run on the console** (boot → New Run →
  blind select → hands), where the `-Ofast` release had died at the same transition. The log is
  1,499,374 B: 91 INGAME snapshots, last frame 3225, and `debug_log_shutdown` as the last line
  (clean HOME exit). The failing release died at frame ~1063 in the menu→blinds transition.
- [ ] Landing gate on the final tree (goldens/boot markers) — flags do not change rendering logic,
  but the build is new and must be judged.
- [ ] Follow-up: identify the SLP and fast-math miscompile; then recover the flags.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [x] `docs/project/CONTEXT.md` (the quoted PSP flags now name the new set)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- The QA harness (scripted WARP BLINDS → CROSS) and its durable markers were probe-only and are
  not part of this change; they live in the `crash/2667-qa` worktree for the follow-up.
- Two hardware settings tests were invalid before this one: `assets/settings.ini` carries `#`
  comments that `src/ini.c` does not skip, so every settings file copied from it silently failed
  to parse and the game kept its defaults. The valid tests used a comment-free file.
- The console powers itself off rather than freezing, which is consistent with an address-error
  exception from a generated instruction, not a logic crash. No hardware EPC is available in
  user mode, so the faulting instruction was not captured.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
