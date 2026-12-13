#!/usr/bin/env python3
"""check-log-exit.py — the debug log must follow the deploy folder and reach the card before exit (#2679).

WHY THIS EXISTS

    On 2026-12-03 a deterministic crash was reproduced on a logging build and produced no
    evidence at all. Two independent reasons, both in `src/main.c`:

    1. the log path was hardcoded to `ms0:/PSP/GAME/PSPalatro`, but builds are deployed as
       `PSP/GAME/PSGame` (the folder every probe uses since #2668), so `fopen` failed and the
       run was silent;
    2. `debug_log_shutdown()` ran AFTER `hal_kernel_exit_game()`, which never returns, so even
       a clean run lost everything buffered since the last per-frame flush — and the clean-exit
       marker with it, which is the only difference between a crash and a clean run in the log.

    `src/main.c` is the PSP entry point and no host suite links it (`make edit-gate` reports it
    as a coverage gap), so the invariant is asserted mechanically here. `check-boot-order.py` is
    the same shape of guard for the same reason (#2671).

CHECKS
    1. The log file is opened by code that derives its folder from the build's asset root
       (`asset_root_path(ASSET_ROOT, ...)`) — not a literal PSPalatro path.
    2. When that open fails, the failure is recorded in `g_debug_log_open_failed` and drawn on
       the boot screen rather than staying silent.
    3. `debug_log_shutdown()` runs before `hal_kernel_exit_game()` in `main()`.
    4. `hal_kernel_exit_game()` itself shuts the log down before `sceKernelExitGame()`,
       so the Quit menu's direct exits flush too.

Exit: 0 ok · 1 a check failed · 2 the source could not be read as expected.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAIN = ROOT / "src" / "main.c"
HAL_KERNEL = ROOT / "src" / "hal" / "hal_kernel.c"


def strip_comments(text):
    """Remove // and /* */ comments: a comment that names a call is not a call (#2671 tripped this)."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def function_body(text, signature):
    """The body of a top-level function, or None when it moved or was renamed.

    Top-level functions in main.c end at the first line that is exactly "}", the
    same rule check-boot-order.py uses for init_more_stuff().
    """
    start = text.find(signature)
    if start < 0:
        return None
    end = re.search(r"\n\}\n", text[start:])
    if not end:
        return None
    return text[start:start + end.start()]


def main():
    try:
        text = strip_comments(MAIN.read_text(encoding="utf-8"))
        hal = strip_comments(HAL_KERNEL.read_text(encoding="utf-8"))
    except OSError as exc:
        print(f"check-log-exit: cannot read sources ({exc})")
        return 2

    failures = []

    # 1. The default path follows the build's asset root. A literal PSPalatro path
    #    is the exact defect: it is not where the build was deployed.
    if "asset_root_path(ASSET_ROOT," not in text:
        failures.append(
            "the debug log path is not derived from ASSET_ROOT — a build deployed under any "
            "other folder name would log nowhere (#2679)")
    else:
        print("  ok   log path derives from ASSET_ROOT")
    if re.search(r'"ms0:/PSP/GAME/[^"]*/debug_', text):
        failures.append(
            'a hardcoded "ms0:/PSP/GAME/<folder>/debug_..." path is still present — it names one '
            "folder, not the one this build was deployed to (#2679)")
    else:
        print("  ok   no hardcoded PSP/GAME/<folder> log path")

    # 2. A failed open is loud: the flag is set, and the boot screen draws it.
    init_body = function_body(text, "bool init_more_stuff(")
    if init_body is None:
        print("check-log-exit: init_more_stuff() not found — update this check with it")
        return 2
    if "g_debug_log_open_failed" not in text or "open_debug_log()" not in text:
        failures.append(
            "open_debug_log()'s failure is not carried into g_debug_log_open_failed — a run with "
            "no log would stay silent (#2679)")
    elif "g_debug_log_open_failed" not in init_body or "game_draw_loading_text(" not in init_body:
        failures.append(
            "init_more_stuff() does not draw the g_debug_log_open_failed warning — a run with no "
            "log would stay silent (#2679)")
    else:
        print("  ok   a failed log open is drawn on the boot screen")

    # 3. Flush before exit, not after it.
    main_body = function_body(text, "int main(")
    if main_body is None:
        print("check-log-exit: main() not found — update this check with it")
        return 2
    shutdown_at = main_body.find("debug_log_shutdown();")
    exit_at = main_body.find("hal_kernel_exit_game();")
    if shutdown_at < 0:
        failures.append("main() does not call debug_log_shutdown() — the buffered log tail never reaches the card (#2679)")
    elif exit_at < 0:
        failures.append("main() no longer calls hal_kernel_exit_game() — update this check with it")
    elif shutdown_at > exit_at:
        failures.append(
            "debug_log_shutdown() runs AFTER hal_kernel_exit_game(), which never returns — "
            "a clean run and a crash end identically in the log (#2679)")
    else:
        print("  ok   debug_log_shutdown() precedes hal_kernel_exit_game()")

    # 4. The Quit menu calls hal_kernel_exit_game() directly, not through main()'s
    #    drain. The choke point itself must flush.
    exit_body = function_body(hal, "void hal_kernel_exit_game(")
    if exit_body is None:
        print("check-log-exit: hal_kernel_exit_game() not found — update this check with it")
        return 2
    hal_shutdown = exit_body.find("debug_log_shutdown();")
    hal_exit = exit_body.find("sceKernelExitGame();")
    if hal_shutdown < 0 or hal_exit < 0 or hal_shutdown > hal_exit:
        failures.append(
            "hal_kernel_exit_game() does not shut the log down before sceKernelExitGame() — the "
            "Quit menu's direct exit would lose the buffered tail (#2679)")
    else:
        print("  ok   hal_kernel_exit_game() flushes before sceKernelExitGame()")

    if failures:
        print("\ncheck-log-exit: FAILED")
        for f in failures:
            print(f"  · {f}")
        return 1
    print("log exit: path follows the deploy folder, failure is visible, buffer is flushed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
