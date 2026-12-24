#!/usr/bin/env python3
"""Control for #2491: refuse to dispatch into a worktree with a live session.

Hermetic: every path is a TemporaryDirectory, herdr is a local stub script in a
temporary PATH, and nothing reads a live fleet, remote or issue.

The control pins BOTH directions the issue names:
  * a live session is refused (and the refusal names it);
  * an errored/dead session is allowed (the two states are not collapsed);
  * a different live session refuses a second agent while the same agent's own
    session does not collide with itself;
  * paths compare by realpath, not by a glob/string shape.
"""

import io
import os
import pathlib
import stat
import sys
import tempfile
import contextlib
import importlib.util
import json
import subprocess

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPTS = ROOT / "scripts"
sys.path.insert(0, str(SCRIPTS))

import dispatch_guard as dg  # noqa: E402

fails: list[str] = []


def check(ok: bool, label: str) -> None:
    print(("  PASS: " if ok else "  FAIL: ") + label)
    if not ok:
        fails.append(label)


def load_dispatch():
    spec = importlib.util.spec_from_file_location("dispatch_live_mod", SCRIPTS / "dispatch.py")
    assert spec and spec.loader
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def fake_herdr(bin_dir: pathlib.Path) -> pathlib.Path:
    herdr = bin_dir / "herdr"
    herdr.write_text(
        "#!/bin/sh\n"
        'case "$1 $2" in\n'
        '  "agent list") cat "$FAKE_AGENT_LIST"; exit 0 ;;\n'
        '  "agent prompt") printf "%s\\n" "$*" >> "$FAKE_PROMPT_LOG"; exit 0 ;;\n'
        "  *) echo 'unexpected herdr call' >&2; exit 3 ;;\n"
        "esac\n"
    )
    herdr.chmod(herdr.stat().st_mode | stat.S_IXUSR)
    return herdr


class FakeHerdr:
    def __init__(self, tmp: pathlib.Path):
        self.bin = tmp / "bin"
        self.bin.mkdir()
        self.rows = tmp / "agents.json"
        self.prompt_log = tmp / "prompts.log"
        fake_herdr(self.bin)
        self.env = dict(
            os.environ,
            PATH=str(self.bin) + os.pathsep + os.environ.get("PATH", ""),
            FAKE_AGENT_LIST=str(self.rows),
            FAKE_PROMPT_LOG=str(self.prompt_log),
        )

    def set_rows(self, rows):
        self.rows.write_text(json.dumps({"result": {"agents": rows}}))
        if self.prompt_log.exists():
            self.prompt_log.unlink()

    def cli(self, *args):
        return subprocess.run(
            [sys.executable, str(SCRIPTS / "dispatch_guard.py"), *args],
            capture_output=True, text=True, env=self.env,
        )

    def wrapper(self, *args):
        return subprocess.run(
            ["bash", str(SCRIPTS / "prompt_agent.sh"), *args],
            capture_output=True, text=True, env=self.env,
        )


def test_classification_and_realpath(tmp: pathlib.Path) -> None:
    for status in ("working", "idle", "done", "blocked", "unknown", "", None):
        check(dg.session_state(status) == dg.LIVE,
              f"status {status!r} is treated as a live session (fail closed)")
    for status in ("failed", "error", "errored", "crashed", "exited", "dead"):
        check(dg.session_state(status) == dg.ERRORED,
              f"status {status!r} is errored, not still running")

    tree = tmp / "wt-a"
    tree.mkdir()
    (tree / "src").mkdir()
    other = tmp / "wt-b"
    other.mkdir()
    link = tmp / "link-a"
    link.symlink_to(tree)
    check(dg.same_worktree(str(tree), str(link)),
          "a symlink to the worktree names the same tree (realpath, not string)")
    check(dg.same_worktree(str(tree / "src"), str(tree)),
          "a session in a subdirectory of the worktree matches it")
    check(not dg.same_worktree(str(tree), str(other)),
          "a different worktree does not match")
    check(not dg.same_worktree("", str(tree)),
          "an empty/missing session cwd is not assumed to match")


def test_cli_and_wrapper(tmp: pathlib.Path) -> None:
    fh = FakeHerdr(tmp)
    tree = tmp / "wt-live"
    tree.mkdir()
    other = tmp / "wt-free"
    other.mkdir()
    link = tmp / "link-live"
    link.symlink_to(tree)

    fh.set_rows([
        {"name": "live-a", "agent_status": "working", "foreground_cwd": str(tree)},
    ])
    r = fh.cli("--worktree", str(tree))
    check(r.returncode == 1, "guard refuses a worktree with a live session (exit 1)")
    check("REFUSED" in r.stderr and "live-a" in r.stderr,
          "refusal names the live session")

    # realpath: session is recorded at the real path, guard is asked through a symlink.
    r = fh.cli("--worktree", str(link))
    check(r.returncode == 1, "guard compares the real path through a symlink")

    # Same agent is not a collision with itself; a second agent is.
    r = fh.cli("--worktree", str(link), "--agent", "live-a")
    check(r.returncode == 0, "the same agent's own live session is not a collision")
    r = fh.cli("--worktree", str(link), "--agent", "second")
    check(r.returncode == 1, "a second agent into that worktree is refused")

    # ERREORED control arm: a failed/errored session is not live.
    fh.set_rows([
        {"name": "dead-a", "agent_status": "failed", "foreground_cwd": str(tree)},
    ])
    r = fh.cli("--worktree", str(tree))
    check(r.returncode == 0, "an errored/dead session is allowed (exit 0)")
    check("ignored errored" in r.stdout, "the errored session is named as ignored")
    r = fh.wrapper("second", str(tree), "do the work", "--wait")
    check(r.returncode == 0, "manual prompt wrapper allows a dead/errored worktree")
    log = fh.prompt_log.read_text() if fh.prompt_log.exists() else ""
    check("agent prompt second do the work --wait" in log,
          "wrapper forwards the prompt and flags to herdr")

    # Live session refuses the wrapper BEFORE herdr is called.
    fh.set_rows([
        {"name": "live-a", "agent_status": "working", "foreground_cwd": str(tree)},
    ])
    r = fh.wrapper("second", str(tree), "do the work")
    check(r.returncode == 1, "manual prompt wrapper refuses a live worktree")
    check(not fh.prompt_log.exists(),
          "refused manual dispatch never reaches herdr agent prompt")

    # A worktree with no sessions is allowed.
    fh.set_rows([])
    r = fh.cli("--worktree", str(other))
    check(r.returncode == 0, "a worktree with no recorded session is allowed")

    # Unreadable herdr is could-not-audit, never a pass.
    fh.rows.write_text("not json")
    r = fh.cli("--worktree", str(other))
    check(r.returncode == 2, "unreadable herdr is could-not-audit (exit 2)")
    check("could-not-audit" in r.stderr, "could-not-audit says why")


def test_dispatch_uses_same_guard(tmp: pathlib.Path) -> None:
    mod = load_dispatch()
    tree_a = tmp / "wt-dispatch-a"
    tree_b = tmp / "wt-dispatch-b"
    tree_a.mkdir()
    tree_b.mkdir()

    orig = {
        "agents": mod.agents, "repo_root": mod.repo_root,
        "held_leases": mod.held_leases, "open_issues": mod.open_issues,
        "open_prs": mod.open_prs, "already_landed": mod.already_landed,
        "issue_dirs": mod.issue_dirs,
    }
    mod.repo_root = lambda: str(tmp)
    mod.held_leases = lambda root: {}
    mod.open_issues = lambda root, limit: (
        [{"number": 9001, "title": "fixture", "labels": [], "body": ""}], [])
    mod.open_prs = lambda root, n: []
    mod.already_landed = lambda *a, **k: (False, "")
    mod.issue_dirs = lambda root, body, dirs: set()
    mod.dt.in_flight_or_none = lambda cwd: None

    try:
        # Two idle agents sharing a tree: each sees the other's live session and
        # is blocked; the clean agent in the other tree is paired.
        mod.agents = lambda: [
            {"name": "a", "pane_id": "p-a", "status": "idle", "cwd": str(tree_a),
             "nested": False, "cwd_missing": False},
            {"name": "b", "pane_id": "p-b", "status": "idle", "cwd": str(tree_a),
             "nested": False, "cwd_missing": False},
            {"name": "c", "pane_id": "p-c", "status": "idle", "cwd": str(tree_b),
             "nested": False, "cwd_missing": False},
        ]
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            rep = mod.propose([9001], conflict_dirs=[])
        paired = [p["agent"] for p in rep["proposals"]]
        reasons = " ".join(b["why"] for b in rep["unassigned"])
        check(paired == ["c"], "dispatch pairs the clean worktree, not the shared one")
        check("shares a worktree with live session" in reasons,
              "dispatch refusal names the live-session collision")

        # Errored session in the tree does not block an idle agent there.
        mod.agents = lambda: [
            {"name": "a", "pane_id": "p-a", "status": "idle", "cwd": str(tree_a),
             "nested": False, "cwd_missing": False},
            {"name": "dead", "pane_id": "p-d", "status": "failed", "cwd": str(tree_a),
             "nested": False, "cwd_missing": False},
        ]
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            rep = mod.propose([9001], conflict_dirs=[])
        paired = [p["agent"] for p in rep["proposals"]]
        check(paired == ["a"], "dispatch allows a tree whose only other session errored")
    finally:
        for k, v in orig.items():
            setattr(mod, k, v)


def main() -> int:
    print("dispatch live-session guard control (#2491)\n")
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        test_classification_and_realpath(tmp)
        test_cli_and_wrapper(tmp)
        test_dispatch_uses_same_guard(tmp)
    if fails:
        print(f"\nFAILED: {len(fails)} case(s)")
        for f in fails:
            print("  -", f)
        return 1
    print("\nOK: live sessions refuse dispatch; errored/dead ones allow it; manual wrapper shares the guard")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
