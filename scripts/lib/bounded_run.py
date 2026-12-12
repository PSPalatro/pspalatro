#!/usr/bin/env python3
"""bounded_run — run a subprocess with a wall-clock cap and no way to read a keyboard.

WHY THIS EXISTS (#2639)
`scripts/issue-lease.sh claim` hung indefinitely, and because
`tests/unit/test_issue_lease.sh` is in the `check-phase` pool the whole phase hung
rather than failing: a `run_check_phase.sh` was found five hours old, blocked, with
0.1 s of CPU. Every subprocess on the claim path was unbounded and inherited the
caller's stdin:

  · `git ls-remote` / `git push` — a transport that never answers, or one that
    decides to ask for a password, waits for as long as it likes;
  · `gh issue view` (the #1990 reachability probe) — no timeout, no stdin guard;
  · `bash scripts/lib/mainline.sh resolve` — same.

Three separate waits, one shape: the process is still the caller's, so nothing
above it can tell "hung" from "slow" and nothing can cap it. A hang has to become a
*verdict* — "could not audit, and here is the step" — inside a bounded time.

WHAT THIS GUARANTEES
  · stdin is `/dev/null` unless the caller passes input. A child cannot inherit a
    live pipe and block reading it, which is the shape the trace showed;
  · the environment is non-interactive (`GIT_TERMINAL_PROMPT=0`, `GCM_INTERACTIVE`,
    an askpass that cannot ask, ssh in batch mode), so a credential problem is an
    error rather than a prompt;
  · every call is capped. Expiry kills the child's whole process group — not just
    the direct child — because a grandchild holding the captured pipe would
    otherwise keep the read open after the cap fired (that is exactly the
    `timeout(1)`-does-not-exist-on-macOS bug `tests/unit/timeout_exec.py` records);
  · expiry raises `StepTimeout`, which *names the command*. The caller turns that
    into its own verdict; nothing here prints and nothing here exits.

The cap is `ISSUE_LEASE_STEP_TIMEOUT` (seconds, default 60). It is deliberately
below the lease test's own cap and far below the check-phase pool's 600 s, so the
narrowest layer reports first and names the step.
"""
from __future__ import annotations

import os
import signal
import subprocess

DEFAULT_STEP_TIMEOUT = 60.0
TIMEOUT_ENV = "ISSUE_LEASE_STEP_TIMEOUT"

# How long to keep draining the pipes after the kill. The group is dead, so this is
# a formality; it exists so a process that escaped the group (setsid) cannot put us
# back in the unbounded wait this module exists to remove.
_DRAIN_SECS = 5.0


class StepTimeout(Exception):
    """A bounded step did not finish in time. `step` is the command, in words."""

    def __init__(self, step: str, seconds: float) -> None:
        super().__init__(f"{step} did not finish within {seconds:g}s")
        self.step = step
        self.seconds = seconds


def step_timeout() -> float:
    """The per-step cap, from ISSUE_LEASE_STEP_TIMEOUT, else DEFAULT_STEP_TIMEOUT.

    A bad or non-positive value falls back to the default rather than disabling the
    cap: the whole point is that there is always one.
    """
    raw = os.environ.get(TIMEOUT_ENV, "").strip()
    if not raw:
        return DEFAULT_STEP_TIMEOUT
    try:
        value = float(raw)
    except ValueError:
        return DEFAULT_STEP_TIMEOUT
    return value if value > 0 else DEFAULT_STEP_TIMEOUT


def noninteractive_env(base: dict[str, str] | None = None) -> dict[str, str]:
    """`base` (default: this process's environment) with prompts turned off.

    An empty GIT_ASKPASS leaves no program for git to ask, and GIT_SSH_COMMAND is
    only supplied when the operator has not set one — overriding a working ssh
    configuration is a worse bug than the one this prevents.
    """
    env = dict(os.environ if base is None else base)
    env["GIT_TERMINAL_PROMPT"] = "0"
    env["GCM_INTERACTIVE"] = "never"
    env["GIT_ASKPASS"] = ""
    env["SSH_ASKPASS"] = ""
    env.setdefault("GIT_SSH_COMMAND", "ssh -o BatchMode=yes")
    return env


def run(argv: list[str], *, cwd: str | None = None, input: str | None = None,
        check: bool = False, timeout: float | None = None,
        env: dict[str, str] | None = None) -> subprocess.CompletedProcess:
    """Run `argv` with a cap, a dead stdin, and the whole group killed on expiry.

    Raises `StepTimeout` (never `subprocess.TimeoutExpired`, which leaves the
    decision — and the naming — to a caller that cannot see the command).
    """
    limit = step_timeout() if timeout is None else timeout
    proc = subprocess.Popen(
        argv,
        cwd=cwd,
        stdin=subprocess.PIPE if input is not None else subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        env=noninteractive_env(env),
        start_new_session=True,
    )
    try:
        # `input` is bytes/str per `text`; communicate closes stdin itself, so a
        # child that reads it (hash-object --stdin, commit-tree) sees EOF at once.
        out, err = proc.communicate(input=input, timeout=limit)
    except subprocess.TimeoutExpired:
        try:
            os.killpg(proc.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass  # raced with the child exiting on its own
        try:
            proc.communicate(timeout=_DRAIN_SECS)
        except subprocess.TimeoutExpired:
            pass  # a survivor outside the group; the cap still holds
        raise StepTimeout(" ".join(argv), limit) from None
    result = subprocess.CompletedProcess(argv, proc.returncode, out, err)
    if check and proc.returncode != 0:
        raise subprocess.CalledProcessError(proc.returncode, argv, out, err)
    return result
