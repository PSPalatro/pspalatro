#!/usr/bin/env python3
"""Control for the dispatcher's execute-path honesty (#2157).

Run: python3 tests/unit/dispatch_execute_honest_control.py
Exit 0 when every case behaves; non-zero with the failing cases named.

#2157: `dispatch.py --execute` printed `done. check progress with: herdr agent
list` when it had dispatched NOTHING, and exited 1. The message said success;
the exit code said failure. Reproduced three times on a clean worktree of
github/main with idle agents and an unclaimed issue -- no lease taken, no agent
prompted, yet `done` printed. The dry-run already had an honest code path (it
prints the full `unassigned:` block naming every blocked agent and the reason);
`--execute` computed those same reasons and threw them away.

The sting: an agent that runs `--execute`, sees `done`, and reports
"dispatched" upstream has described work that does not exist. That is how a
queue looks tended for ~40 minutes while it drains nothing.

WHAT THIS CONTROL PINS -- both directions, because a one-directional test
passes against a tool that never prints `done` at all:

  1. Fully blocked fleet: `done` is NOT printed, the message states plainly
     that nothing was dispatched, and the exit code is non-zero.
  2. One safe pair: `done` IS printed, the agent is actually prompted, and the
     exit code is 0.
  3. The `src` lock case: the unassigned block names the busy agent and the
     directories it holds, so the operator knows what to free -- the issue is
     reported as blocked by a real cause, not silently dropped.
  4. A proposal skipped mid-execute (agent went working): NOTHING was
     dispatched, so `done` is not printed and the exit code is non-zero.

The control drives the REAL propose() -> execute() -> main() path against a
synthetic fleet in a temp directory. No live gh, herdr, git remote, or agent
is read: every outside call is stubbed, and the stubs are restored after each
case so a leak cannot make a later case pass for the wrong reason.
"""

import contextlib
import importlib.util
import io
import pathlib
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
DISPATCH = ROOT / "scripts" / "dispatch.py"

# A screen with no refusal on it -- the agent is genuinely idle.
CLEAN_SCREEN = """
 ⣾ Finished. Nothing to do.
> _
"""


def load():
    """Import dispatch.py without executing its main()."""
    spec = importlib.util.spec_from_file_location("dispatch_mod", DISPATCH)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load {DISPATCH}")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


class World:
    """A synthetic fleet in a temp dir, with every outside call stubbed.

    `busy_agents` get a real `src/` subdir in their worktree so the conflict
    rule sees them as holding it. `idle_agents` get a clean worktree. The
    issue body names `src/...` so it clashes with a busy agent and is safe
    when no agent holds `src`.
    """

    def __init__(self, mod, idle_agents, busy_agents, tmp,
                 prompt_issues=None, status="idle", files=()):
        self.mod = mod
        self.idle_agents = idle_agents
        self.busy_agents = busy_agents
        self.tmp = tmp
        self.prompt_issues = prompt_issues if prompt_issues is not None else []
        self.status = status
        self.prompts = []          # (agent, prompt_text) actually prompted
        self.claims = []          # issues actually claimed
        self.calls = []
        # Files to create in the temp root, so issue_dirs() can resolve an
        # issue body that names them. Without this the basename lookup finds
        # nothing and issue_dirs fails closed (returns None = clashes with
        # everything), which is not the case under test.
        for rel in files:
            p = pathlib.Path(tmp) / rel
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text("# fixture\n")

    # -- the fleet propose() will see --------------------------------------

    def fleet(self):
        rows = []
        for name in self.idle_agents:
            wt = pathlib.Path(self.tmp) / f"wt-{name}"
            (wt / "src").mkdir(parents=True, exist_ok=True)
            rows.append({"name": name, "pane_id": f"p-{name}",
                         "status": "idle", "cwd": str(wt),
                         "nested": False, "cwd_missing": False})
        for name in self.busy_agents:
            wt = pathlib.Path(self.tmp) / f"wt-{name}"
            (wt / "src").mkdir(parents=True, exist_ok=True)
            rows.append({"name": name, "pane_id": f"p-{name}",
                         "status": "working", "cwd": str(wt),
                         "nested": False, "cwd_missing": False})
        return rows

    # -- the stubs ----------------------------------------------------------

    def run(self, cmd, cwd=None):
        self.calls.append(cmd)
        if cmd[:3] == ["herdr", "agent", "prompt"]:
            # cmd = herdr agent prompt <name> <text>; the issue is in the text.
            self.prompts.append((cmd[3], cmd[4] if len(cmd) > 4 else ""))
            return 0, "", ""
        if "claim" in cmd:
            # cmd = bash scripts/issue-lease.sh claim <issue> <identity>
            self.claims.append(cmd[-2])
            return 0, "OK", ""
        if cmd[:2] == ["git", "ls-remote"]:
            return 0, "aaa111\trefs/heads/main\n", ""
        if cmd[:2] == ["git", "worktree", "list"]:
            return 0, "", ""          # no worktrees -> nothing nested
        return 0, "", ""

    def current_status(self, name):
        return self.status

    def read_screen(self, name, lines=60):
        return CLEAN_SCREEN

    # -- install / restore --------------------------------------------------

    def install(self):
        self.saved = {k: getattr(self.mod, k) for k in
                      ("agents", "held_leases", "open_prs", "open_issues",
                       "repo_root", "read_screen", "current_status", "run",
                       "have")}
        self.saved_dt = self.mod.dt.in_flight_or_none
        self.saved_landed = self.mod.already_landed
        self.mod.repo_root = lambda: str(self.tmp)
        self.mod.agents = self.fleet
        self.mod.held_leases = lambda root: {}
        self.mod.open_prs = lambda root, n: []
        self.mod.open_issues = lambda root, limit: ([], [])
        self.mod.read_screen = self.read_screen
        self.mod.current_status = self.current_status
        self.mod.run = self.run
        self.mod.have = lambda binary: True
        self.mod.dt.in_flight_or_none = lambda cwd: {
            "in_flight": False, "unknown": False, "unmerged": 0, "dirty": 0,
            "branch": "main", "repo": "fixture"}
        self.mod.already_landed = lambda root, issue, symbols=None: (
            False, "fixture: not landed")
        # The worktree-path cache is module-level and persists across propose()
        # calls in this process; reset it so each case starts clean.
        self.mod._worktree_paths = None
        self.mod._primary_worktree = None

    def restore(self):
        for k, v in self.saved.items():
            setattr(self.mod, k, v)
        self.mod.dt.in_flight_or_none = self.saved_dt
        self.mod.already_landed = self.saved_landed


def run_execute(mod, world, issue_body):
    """Run the real main() with --execute against the synthetic fleet.

    Returns (exit_code, stdout_text). The issue body is what decides whether
    the issue clashes with a busy agent's `src/`. The issue is supplied through
    the open_issues stub (not --include, which carries no body) so that
    issue_dirs() sees the body and can resolve the named files.
    """
    world.install()
    try:
        mod.open_issues = lambda root, limit: (
            [{"number": 2157, "title": "t", "labels": [], "body": issue_body}], [])
        argv = ["dispatch.py", "--execute"]
        old_argv = sys.argv
        sys.argv = argv
        buf = io.StringIO()
        try:
            with contextlib.redirect_stdout(buf):
                code = mod.main()
        finally:
            sys.argv = old_argv
        return code, buf.getvalue()
    finally:
        world.restore()


CASES = []


def case(name):
    def deco(fn):
        CASES.append((name, fn))
        return fn
    return deco


mod = load()

# An issue that touches src/ -- clashes with any agent holding src/.
BODY_TOUCHES_SRC = "Fix `src/dispatch.py` so `--execute` reports honestly."
# An issue that touches tests/unit/ -- a conflict dir the busy agent does NOT
# hold (it holds only src/), so the pair is safe. This is the #2158 per-issue
# rule: the clash is computed from what the ISSUE touches, not from what the
# agent has checked out.
BODY_TOUCHES_TESTS = "Add `tests/unit/dispatch_execute_honest_control.py`."


@case("a fully blocked fleet prints NOTHING, not `done`, and exits non-zero")
def _1():
    """The #2157 reproduction: one busy agent holding src/, one idle agent,
    one issue that touches src/. Nothing can dispatch. `done` must NOT print,
    the message must say nothing was dispatched, and the exit code must be 1.
    """
    with tempfile.TemporaryDirectory() as tmp:
        w = World(mod, idle_agents=["a"], busy_agents=["b"], tmp=tmp)
        code, out = run_execute(mod, w, BODY_TOUCHES_SRC)
        assert "done." not in out, (
            "a fully blocked fleet must NOT print `done` -- that is the #2157 "
            f"lie. Output:\n{out}"
        )
        assert "dispatched NOTHING" in out, (
            f"the message must state plainly that nothing was dispatched:\n{out}"
        )
        assert code != 0, (
            f"the exit code must be non-zero when nothing dispatched, got {code}"
        )
        assert not w.prompts, f"no agent may be prompted: {w.prompts}"
        assert not w.claims, f"no lease may be taken: {w.claims}"


@case("the src lock is reported with the busy agent and the directories")
def _2():
    """The second half of #2157: the dry-run already names the blocker; the
    execute path must surface the same reason, not silently propose nothing.
    The operator must see WHICH agent holds WHAT, so they know what to free.
    """
    with tempfile.TemporaryDirectory() as tmp:
        w = World(mod, idle_agents=["a"], busy_agents=["b"], tmp=tmp)
        code, out = run_execute(mod, w, BODY_TOUCHES_SRC)
        assert "unassigned:" in out, f"the unassigned block must print:\n{out}"
        assert "b" in out, (
            f"the busy agent 'b' must be named as the blocker:\n{out}"
        )
        assert "src" in out, (
            f"the held directory 'src' must be named:\n{out}"
        )
        assert "already claimed by" in out, (
            f"the reason must say 'already claimed by':\n{out}"
        )


@case("one safe pair prints `done`, prompts the agent, and exits 0")
def _3():
    """Non-vacuity for _1: when a pair CAN run, it MUST run. `done` prints,
    the agent is prompted, the lease is taken, and the exit code is 0. A
    control that only checks the blocked direction passes against a tool that
    never dispatches anything.
    """
    with tempfile.TemporaryDirectory() as tmp:
        w = World(mod, idle_agents=["a"], busy_agents=[], tmp=tmp)
        code, out = run_execute(mod, w, BODY_TOUCHES_SRC)
        assert "done." in out, f"a dispatched pair must print `done`:\n{out}"
        assert "dispatched NOTHING" not in out, (
            f"a real dispatch must NOT print NOTHING:\n{out}"
        )
        assert code == 0, f"a dispatched pair must exit 0, got {code}"
        assert len(w.prompts) == 1 and "#2157" in w.prompts[0][1], (
            f"the issue must be prompted: {w.prompts}"
        )
        assert "2157" in w.claims, f"the lease must be taken: {w.claims}"


@case("an issue touching tests/unit/ is NOT blocked by an agent holding only src/")
def _4():
    """#2158's per-issue conflict rule, seen from the execute path. An agent
    working in src/ must not block an issue that touches only tests/unit/ --
    the fleet-wide stall #2158 is about. The clash is computed from what the
    ISSUE touches, not from what the agent has checked out. The pair dispatches
    and exits 0.
    """
    with tempfile.TemporaryDirectory() as tmp:
        w = World(mod, idle_agents=["a"], busy_agents=["b"], tmp=tmp,
                  files=["tests/unit/dispatch_execute_honest_control.py"])
        code, out = run_execute(mod, w, BODY_TOUCHES_TESTS)
        assert code == 0, f"a tests-only issue must dispatch, got {code}:\n{out}"
        assert "done." in out, f"the pair must print `done`:\n{out}"
        assert len(w.prompts) == 1 and "#2157" in w.prompts[0][1], (
            f"the issue must be prompted: {w.prompts}"
        )


@case("a proposal skipped mid-execute prints NOTHING and exits non-zero")
def _5():
    """A pair that looked safe at propose() time but went working before the
    prompt: nothing was dispatched, so `done` must NOT print and the exit code
    must be non-zero. The skip is reported per-proposal, not swallowed.
    """
    with tempfile.TemporaryDirectory() as tmp:
        w = World(mod, idle_agents=["a"], busy_agents=[], tmp=tmp,
                  status="working")
        code, out = run_execute(mod, w, BODY_TOUCHES_SRC)
        assert "done." not in out, (
            f"a skipped pair must NOT print `done`:\n{out}"
        )
        assert "dispatched NOTHING" in out, (
            f"the message must say nothing was dispatched:\n{out}"
        )
        assert code != 0, f"exit code must be non-zero, got {code}"
        assert not w.prompts, f"a working agent must not be prompted: {w.prompts}"


@case("no idle agents at all prints NOTHING and exits non-zero")
def _6():
    """Every agent busy: the fleet has no capacity. Same honesty rule -- no
    `done`, non-zero exit, no prompt.
    """
    with tempfile.TemporaryDirectory() as tmp:
        w = World(mod, idle_agents=[], busy_agents=["a", "b"], tmp=tmp)
        code, out = run_execute(mod, w, BODY_TOUCHES_SRC)
        assert "done." not in out, f"no capacity must NOT print `done`:\n{out}"
        assert "dispatched NOTHING" in out, (
            f"the message must say nothing was dispatched:\n{out}"
        )
        assert code != 0, f"exit code must be non-zero, got {code}"
        assert not w.prompts, f"no agent may be prompted: {w.prompts}"


def main() -> int:
    passed = failed = 0
    for name, fn in CASES:
        try:
            fn()
        except AssertionError as e:
            failed += 1
            print(f"  FAIL: {name}\n         {e}")
        except Exception as e:  # noqa: BLE001 - a control that errors is a failure
            failed += 1
            print(f"  ERROR: {name}\n         {type(e).__name__}: {e}")
        else:
            passed += 1
            print(f"  ok:   {name}")
    print(f"\n=== {len(CASES)} cases: {passed} passed, {failed} failed ===")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
