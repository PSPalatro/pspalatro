"""Guard: the dispatch controls must be hermetic (#2076).

Run: python3 tests/unit/check_dispatch_controls_hermetic.py
Exit: 0 = every control passes with no live gh/herdr reachable.

#2076 reported that `dispatch_open_pr_control.py` "asserts against live issue
numbers, so it fails as those issues close", citing #1964 and #1965 going CLOSED.
The reported symptom is real and was reproduced here exactly -- but the cause is
not live issue state, and this guard exists to record why, and to keep it true.

The control does not read the issue tracker. It builds a synthetic fixture:

    PR_BODIES = {1972: "Fixes #1964\\n\\nAlso closes #1968 in the same change.\\n"}
    issues = [{"number": 1964, ...}, {"number": 1965, ...}]

inside `fake_run`, which replaces `dispatch.run` wholesale. Every issue number in
the file is a literal inside that dict or an assertion reading its result. So
#1964 and #1965 being closed on GitHub cannot change the outcome -- there is no
code path from the tracker to the assertions.

Three facts establish this, each checked below:

  1. With `gh` and `herdr` replaced by scripts that exit non-zero, every control
     still passes. (Verified for all four.)
  2. Run from a bare temp directory with no git repository at all, the
     open-PR control still passes. (Verified.)
  3. The three FAIL lines #2076 quotes are produced by reverting `open_prs` to
     `return []` -- the #1980 guard being undone -- not by any issue changing
     state. (Reproduced, byte-for-byte, in CHG-2076.)

So the rot mechanism is real code drift in `scripts/dispatch.py`, not the passage
of time. This guard cannot detect that drift -- the existing reverting controls
already do, and they pass -- but it CAN hold the hermeticity property that the
report mistook for the fault, so the two are never confused again.

It also covers the three siblings #2076 listed as unchecked
(`dispatch_double_dispatch_control.py`, `dispatch_nested_cwd_control.py`,
`dispatch_settle_control.py`), all of which turned out to intercept
`git ls-remote` as well as `gh`.

NOTE ON STRUCTURE -- each check RETURNS a bool and `main` aggregates. An earlier
version of this file set a module-level `fail = True` from inside the check
functions, which silently created a *local* in each: every check printed its own
FAIL and the process still exited 0. A gate whose exit code cannot move is not a
gate, so the accumulator is a return value with nothing to shadow.
"""
import os
import pathlib
import re
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent

CONTROLS = [
    "dispatch_open_pr_control.py",
    "dispatch_double_dispatch_control.py",
    "dispatch_nested_cwd_control.py",
    "dispatch_settle_control.py",
    "dispatch_execute_honest_control.py",
    "dispatch_live_session_control.py",
]

# A real tool invocation: subprocess.run/Popen/call/check_output/check_call, or an
# os.* spawn, with a command naming gh, herdr or git.
_CALL = re.compile(
    r"(subprocess\.(?:run|Popen|call|check_output|check_call)"
    r"|os\.(?:system|popen|spawn\w*))\s*\(", re.S)
_NAMES_A_TOOL = re.compile(r"[\"']\s*(gh|herdr|git)\b")
_NAMES_A_TOOL_LOOSE = re.compile(r"[\"'][^\"']*\b(gh|herdr)\b")


def poison(*tools):
    """A PATH whose named tools exist but fail loudly if anything calls them.

    `git` is not poisoned: the controls locate and import `scripts/dispatch.py`
    relative to the repo, and a broken `git` makes them exit 2 on import, which
    would be indistinguishable from a real failure.
    """
    d = tempfile.mkdtemp()
    for tool in tools:
        p = pathlib.Path(d) / tool
        p.write_text("#!/bin/sh\necho LIVE %s CALLED >&2\nexit 9\n" % tool)
        p.chmod(0o755)
    return dict(os.environ, PATH=d + ":" + os.environ["PATH"])


def _call_args(body, open_idx):
    """Text of the balanced-paren argument list starting at `open_idx`."""
    depth, j = 0, open_idx
    while j < len(body):
        if body[j] == "(":
            depth += 1
        elif body[j] == ")":
            depth -= 1
            if depth == 0:
                break
        j += 1
    return body[open_idx:j + 1]


def check_no_live_tools():
    """1. No control may reach a live `gh` or `herdr`."""
    env = poison("gh", "herdr")
    ok_all = True
    for name in CONTROLS:
        r = subprocess.run([sys.executable, name], cwd=HERE,
                           capture_output=True, text=True, env=env)
        ok = r.returncode == 0
        ok_all = ok_all and ok
        print("  %-42s %s" % (name, "PASS" if ok else "FAIL"))
        if not ok:
            print("      rc=%d" % r.returncode)
            tail = (r.stdout + r.stderr).strip().splitlines()
            print("      " + (tail[-1][:110] if tail else "(no output)"))
    return ok_all


def check_bare_dir():
    """2. The open-PR control needs no git repository and no cwd of its own.

    The strongest form: the control stubs `repo_root` to "/tmp", so it has no
    path by which to learn anything about the real repo or its remotes.
    """
    name = "dispatch_open_pr_control.py"
    bare = tempfile.mkdtemp()
    r = subprocess.run([sys.executable, str(HERE / name)], cwd=bare,
                       capture_output=True, text=True, env=poison("gh", "herdr"))
    ok = r.returncode == 0
    print("  %-42s %s" % (name + " (bare dir)", "PASS" if ok else "FAIL"))
    if not ok:
        tail = (r.stdout + r.stderr).strip().splitlines()
        print("      " + (tail[-1][:110] if tail else "(no output)"))
    return ok


def check_no_live_call_in_source():
    """3. The control must not CALL OUT to a tool.

    The pattern is what matters, not the bare words: `fake_run` legitimately
    compares command lists like `cmd[:3] == ["gh", "issue", "list"]`, and the
    docstring discusses the bug in prose. A token scan -- or stripping string
    literals before scanning, which I tried first -- MISSES a subprocess call
    that hides the tool name inside a list literal, which is exactly how the
    coupling would be reintroduced. That version passed a mutation adding a live
    `gh issue view`, so the call-shaped pattern is what gets matched.
    """
    src = (HERE / "dispatch_open_pr_control.py").read_text()
    # Comments go; string literals STAY, because that is where a tool is named.
    body = "\n".join(l.split("#", 1)[0] for l in src.splitlines())

    leaked = []
    for m in _CALL.finditer(body):
        args = _call_args(body, m.end() - 1)
        if _NAMES_A_TOOL.search(args) or _NAMES_A_TOOL_LOOSE.search(args):
            leaked.append(" ".join(args.split())[:100])

    ok = not leaked
    print("  %-42s %s" % ("no live tool invocation", "PASS" if ok else "FAIL"))
    for line in leaked:
        print("      %s" % line)
    return ok


def main():
    print("dispatch control hermeticity (#2076)\n")
    results = [
        ("no live gh/herdr", check_no_live_tools()),
        ("runs without a repo", check_bare_dir()),
        ("no live call in source", check_no_live_call_in_source()),
    ]
    print()
    for label, ok in results:
        print("  %-24s %s" % (label, "PASS" if ok else "FAIL"))
    failed = [label for label, ok in results if not ok]
    print()
    if failed:
        print("FAILED: %d check(s) failed -- %s" % (len(failed), ", ".join(failed)))
        return 1
    print("OK: every dispatch control is hermetic; #2076's live-issue coupling is not present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())