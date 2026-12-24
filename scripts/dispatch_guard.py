#!/usr/bin/env python3
"""Refuse to dispatch into a worktree whose session is still live (#2491).

The collision this prevents was measured: a dispatch was re-sent onto
`worktree-2480` because its agent was believed dead. The session was still
running, and two agents edited and tested the same tree until one backed out.

One rule, used by `scripts/dispatch.py` and the manual prompt wrapper
`scripts/prompt_agent.sh`:

  * a worktree with a **live** session refuses a second agent (exit 1);
  * an **errored** session is not live, so the worktree is allowed (exit 0);
  * no row for the worktree means no session, so it is allowed;
  * an unreadable herdr answer is **could-not-audit** (exit 2), never a pass.

Herdr reports `agent_status` (idle, working, blocked, done, unknown). None of
those proves the session process is gone, so all of them are live; an explicit
error state (`failed`/`error`/`errored`/`crashed`/`exited`/`dead`) is the only
thing that proves it is not still running. A missing/unknown status fails
closed as live.

Paths are compared with `os.path.realpath`: `/tmp` vs `/private/tmp` on macOS
and symlinked worktrees must name the same tree, not two globs.

Usage:
    python3 scripts/dispatch_guard.py --worktree <path> [--agent <name>]
      --agent is the agent being prompted: its OWN live session is not a
      collision with itself. A different live session in the tree still is.

Exit codes: 0 allowed · 1 refused (live session) · 2 could not audit.
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys

# A status that proves the session is no longer running. Herdr's live
# vocabulary is idle/working/blocked/done/unknown; these error spellings cover
# the harnesses that report a dead turn/proces explicitly.
ERRORED_STATUSES = frozenset({"error", "errored", "failed", "crashed", "exited", "dead"})

LIVE = "live"
ERRORED = "errored"


def session_state(status: str | None) -> str:
    """Classify one agent row's status as live or errored.

    Missing, empty or unrecognised statuses are LIVE (fail closed): a session
    we cannot prove dead is still a session that may be running.
    """
    value = (status or "").strip().lower()
    return ERRORED if value in ERRORED_STATUSES else LIVE


def is_live_status(status: str | None) -> bool:
    return session_state(status) == LIVE


def real_path(path: str) -> str:
    if not path:
        return ""
    return os.path.realpath(os.path.expanduser(path))


def same_worktree(a: str, b: str) -> bool:
    """True when two paths name the same worktree (or one sits inside it)."""
    ra, rb = real_path(a), real_path(b)
    if not ra or not rb:
        return False
    ra = ra.rstrip(os.sep) or os.sep
    rb = rb.rstrip(os.sep) or os.sep
    if ra == rb:
        return True
    return ra.startswith(rb + os.sep) or rb.startswith(ra + os.sep)


def parse_agents(output: str) -> list[dict]:
    try:
        payload = json.loads(output)
        rows = payload.get("result", {}).get("agents", [])
    except (ValueError, AttributeError) as exc:
        raise ValueError(f"unreadable herdr agent list: {exc}") from exc
    if not isinstance(rows, list):
        raise ValueError("unreadable herdr agent list: agents is not a list")
    return [r for r in rows if isinstance(r, dict)]


def fetch_agents(run=None) -> tuple[list[dict] | None, str]:
    """Read `herdr agent list`; returns (rows, why) with rows None on failure."""
    runner = run or _run
    try:
        rc, out, err = runner(["herdr", "agent", "list"])
    except Exception as exc:  # missing binary, timeout, control stub raising
        return None, f"herdr agent list failed: {exc}"
    if rc != 0:
        return None, f"herdr agent list failed: {(err or out or 'no output').strip()}"
    try:
        return parse_agents(out), ""
    except ValueError as exc:
        return None, str(exc)


def row_cwd(row: dict) -> str:
    return row.get("foreground_cwd") or row.get("cwd") or ""


def live_sessions_in(worktree: str, rows: list[dict], agent: str | None = None) -> tuple[list[dict], list[dict]]:
    """Return (live, errored) sessions in `worktree`.

    `agent` is the caller's own identity: its session is not a collision with
    itself. A second agent in that tree is always a refusal.
    """
    live: list[dict] = []
    errored: list[dict] = []
    for row in rows:
        cwd = row_cwd(row)
        if not same_worktree(cwd, worktree):
            continue
        if agent and row.get("name") == agent:
            continue
        if is_live_status(row.get("agent_status")):
            live.append(row)
        else:
            errored.append(row)
    return live, errored


def describe(rows: list[dict]) -> str:
    return ", ".join(
        f"{r.get('name', '?')} (status={r.get('agent_status', '?')})" for r in rows
    )


def guard(worktree: str, agent: str | None = None, run=None) -> tuple[int, str]:
    """Console-independent decision: (exit_code, message)."""
    if not worktree:
        return 2, "could-not-audit — no worktree given"
    rows, why = fetch_agents(run)
    if rows is None:
        return 2, f"could-not-audit — {why}"
    live, errored = live_sessions_in(worktree, rows, agent)
    target = real_path(worktree)
    if live:
        return 1, (
            f"REFUSED — {target} has a live session: {describe(live)}. "
            "Prompt the existing agent or pick a free worktree; do not start a "
            "second agent here."
        )
    note = f" (ignored errored session(s): {describe(errored)})" if errored else ""
    return 0, f"ok — no live session in {target}{note}"


def _run(cmd: list[str]) -> tuple[int, str, str]:
    try:
        p = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
        return p.returncode, p.stdout, p.stderr
    except (OSError, subprocess.SubprocessError) as exc:
        return 127, "", str(exc)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--worktree", required=True, help="worktree path being dispatched into")
    ap.add_argument("--agent", default=None, help="the agent being dispatched/prompted")
    args = ap.parse_args()
    rc, message = guard(args.worktree, args.agent)
    stream = sys.stdout if rc == 0 else sys.stderr
    print(f"dispatch_guard: {message}", file=stream)
    return rc


if __name__ == "__main__":
    raise SystemExit(main())
