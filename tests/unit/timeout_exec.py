#!/usr/bin/env python3
"""timeout_exec.py — run a command with a wall-clock cap, killing its whole tree.

Why not `timeout(1)`: macOS does not ship it (coreutils installs `gtimeout`), and
the check-phase pool has to behave the same on every host that runs the suite.
Why not `subprocess.call(cmd, timeout=...)`: that kills the direct child only. A
nested `make -C tests/unit check-x` spawns its own children, and killing make
leaves a grandchild holding the captured log open — the pool would then hang in a
different place than the one it timed out.

Exit codes: the command's own code, or 124 on expiry (the `timeout(1)`
convention), or 127 when the command could not be executed at all.
"""

from __future__ import annotations

import os
import signal
import subprocess
import sys


def main(argv: list[str]) -> int:
    if len(argv) < 3:
        print("usage: timeout_exec.py <seconds> <command> [args...]", file=sys.stderr)
        return 2

    try:
        limit = float(argv[1])
    except ValueError:
        print(f"timeout_exec: not a number of seconds: {argv[1]!r}", file=sys.stderr)
        return 2
    if limit <= 0:
        print(f"timeout_exec: the cap must be positive, got {limit:g}", file=sys.stderr)
        return 2

    cmd = argv[2:]
    try:
        # start_new_session puts the child in its own process group, so the
        # timeout can reap the grandchildren it spawns rather than orphaning them.
        with subprocess.Popen(cmd, start_new_session=True) as proc:
            try:
                return proc.wait(timeout=limit)
            except subprocess.TimeoutExpired:
                try:
                    os.killpg(proc.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass  # raced with the child exiting on its own
                proc.wait()
                print(
                    f"timeout_exec: {limit:g}s exceeded, killed process group: "
                    f"{' '.join(cmd)}",
                    file=sys.stderr,
                )
                return 124
    except FileNotFoundError as exc:
        print(f"timeout_exec: {exc}", file=sys.stderr)
        return 127


if __name__ == "__main__":
    sys.exit(main(sys.argv))
