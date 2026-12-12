---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2679-log-path-and-exit-flush

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-06 |
| Last updated | 2026-12-06 |
| Owner | build agent |

## Context

On 2026-12-03 a deterministic run-start crash was reproduced on a logging build after a power
cycle and an ARK-4 reinstall — and left **no evidence at all**. Two independent faults in
`src/main.c`, both fatal to the only instrument that could have named the cause:

1. The log path was compiled as `ms0:/PSP/GAME/PSPalatro/debug_<build>.log` unless `PSP_LOG_DIR`
   was set, and nothing set it. Builds since #2668 deploy as `PSP/GAME/PSGame`, so `fopen` failed,
   nothing was written, and the run was silent.
2. `debug_log_shutdown()` sat *after* `hal_kernel_exit_game()`, and `sceKernelExitGame()` never
   returns. Even a clean HOME exit lost everything buffered since the last per-frame flush — and
   the clean-exit marker with it, which is the only thing distinguishing a crash from a clean run
   in the log.

The same hardcoded path also re-created the #1857 failure: every runtime wrote to one folder, so a
log could not be attributed to the build that produced it. A failed open was equally silent, so
"the log is empty" could mean no events, no file, or a crash before the first flush.

## Approach

- **One root, stated once.** The default path is now `asset_root_path(ASSET_ROOT, "debug_<build>.log")`
  — the same `ms0:/PSP/GAME/$(PSP_BASE)` the Makefile already compiles for the asset loader, and the
  same value `deploy-card` asserts against the destination. Log and assets cannot disagree about
  where the game lives. `asset_root_path()` is a pure addition to `src/asset_root.c`, so
  `test_asset_root` pins it: non-empty root joins, empty root (host) keeps the bare name, an
  absolute name is left alone, an overflow is refused rather than truncated.
- **A fallback, not silence.** If the folder-derived path does not open, a bare name is tried: on
  the PSP the working directory is the game directory, which is where the loader already resolves
  relative asset paths. The successful fallback logs a `log_fallback` event naming both paths.
- **A visible failure.** `debug_log_init()` now returns whether it opened a file. When neither path
  does, `main.c` sets `g_debug_log_open_failed` and `init_more_stuff()` draws
  `WARNING: debug log could not be opened` on the boot screen — the log is exactly what is missing,
  so the screen has to say it.
- **Flush at the choke point.** `debug_log_shutdown()` moves before `hal_kernel_exit_game()` in
  `main()` for the HOME path, and `hal_kernel_exit_game()` itself shuts the log down before
  `sceKernelExitGame()` so the Quit menu's direct exits (four call sites) flush too. Shutdown is
  idempotent, so the HOME path's earlier call makes the wrapper's a no-op.
- **A mechanical guard.** `src/main.c` has no host suite, and the failure was invisible until it
  mattered. `scripts/check-log-exit.py` asserts the source-order facts on every commit: the path
  derives from `ASSET_ROOT`, no hardcoded `PSP/GAME/<folder>/debug_` literal remains, the failure is
  drawn, shutdown precedes exit, and the HAL wrapper flushes. It fails on the pre-fix tree and is
  wired into the pre-commit fast lane beside `check-boot-order` (#2671, the same shape of defect).

Trade-off considered: writing a relative name only (no `PSP_BASE` at all) would also follow the
deploy folder, but it gives the log no compiled identity and makes a wrong-working-directory launch
silent again. The asset-root path is assertable before deployment, so it stays the default and the
relative name is only the fallback.

## Tasks

- Add `asset_root_path()` to `src/asset_root.c` / `.h` and pin it in `tests/unit/test_asset_root.c`.
- Derive the default log path from `ASSET_ROOT` in `main.c`; keep `PSP_LOG_DIR` as the deliberate
  override; add the working-directory fallback and its `log_fallback` event.
- Return `bool` from `debug_log_init()` and update the weak stub in `tests/unit/test_stubs.c`.
- Draw the failed-open warning in `init_more_stuff()` after the fonts exist.
- Move `debug_log_shutdown()` before `hal_kernel_exit_game()`; flush in the HAL exit wrapper.
- Add `scripts/check-log-exit.py` and wire it into `scripts/pre-commit-checks.sh`.

## Verification

- [x] `make edit-gate`: build ok; `test_asset_root` passes (20 checks, including the new paths).
      Exit **3 = coverage gap** for `src/main.c`, `src/hal/hal_kernel.c` and `src/debug_log.c`, and
      no host suite applies: `main.c` is the PSP entry point, `hal_kernel.c` is the `sceKernel*`
      HAL (PSP headers only), and `debug_log.c`'s file branch is `#ifndef HOST_TEST`. The path
      decision they call is the part with a suite.
- [x] `scripts/check-log-exit.py` passes here and fails on the pre-fix `main.c` and
      `hal_kernel.c` with all four findings (checked both ways, per the #2671 precedent).
- [x] PPSSPP boot of a build made with `PSP_BASE=PSGame-logtest`: the log appeared at
      `PSP/GAME/PSGame-logtest/debug_v4096-dirty_6d0a6ddd.log` (1,043,637 B, 11,504 lines, last
      frame 2266), and **no new log appeared under `PSP/GAME/PSPalatro`** — the folder the old
      hardcoded path named.
- [x] Hardware, on the console (PSP-3000, 6.61, ARK-4; build `v4097-dirty_51fc35cf` deployed by
      `make deploy-card NAME=PSGame`): the two directions now differ, which is the whole point.
      - **Power-off / crash-like:** log ends mid-stream at `frame_start` frame 540, **no**
        `debug_log_shutdown` (247,312 B, sha256 `4c69ee35…`).
      - **Menu-only HOME exit:** log ends with
        `{"…","e":"init","step":"debug_log_shutdown","ok":true}` as the **last line** (30,742 lines,
        2,804,950 B, frame 6100, sha256 `d06109cb…`), and no `suspend_cb`.
      Both files were written to `PSP/GAME/PSGame/debug_v4097-dirty_51fc35cf.log`; no log appeared
      under `PSP/GAME/PSPalatro`.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- `PSP_LOG_DIR` remains honoured first, so a deliberate build-time target still wins. Its failure
  falls through to the same working-directory fallback, which is better than the old silence.
- The QA driver's marker file (`ms0:/PSP/GAME/PSPalatro/qa_markers.log`, `tests/integration/qa_case.sh`)
  is a *separate* hardcoded path of the same class. It is deliberately out of scope here: QA runs
  under PPSSPP against the canonical `PSPalatro` runtime, not the card. Filing it as its own issue
  would be the honest follow-up if the QA lane ever moves to another folder.
- Evidence kept: the four hardware logs (power-off, two run-start crashes, clean HOME exit) in the
  session temp directory, not committed. The PPSSPP runtimes `PSGame-logtest` and
  `PSPalatro-log-2679` were only scratch for the path proof and can be removed.
- The two run-start crashes met during the hardware check are #2667, not this change: the BLINDS →
  INGAME freeze reproduces on `v4097` release and turns the console off on AC. Recorded there.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
