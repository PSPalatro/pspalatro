#!/usr/bin/env python3
"""Control for the dispatcher's nested-worktree skip reasons (#2000).

herdr reports agent 'a' with foreground_cwd
'worktree-rapid-meadow-ff6e/.worktrees/hermes-e5e87268'. That path no longer
exists -- the worktree was removed once its only contents (three duplicate
#1495 commits, preserved on github/rescue/1495-screen-shake-from-nested) were
confirmed superseded on main by afdc067e.

But dispatch.py still hard-skipped 'a', because the check is a STRING TEST on a
cached path:

    "nested": "/.worktrees/" in cwd

Nothing in the tree can ever make that agent dispatchable again. Not pruning, not
reading the agent, not removing anything else. The skip line nonetheless said
"nested worktree, re-home before dispatch" -- which sent the operator hunting a
directory that was already gone.

THE GUARD ITSELF IS CORRECT AND IS NOT WEAKENED HERE. It exists because herdr
reports a nested agent as an ordinary idle agent in a plausible directory, which
is where the a/b session collision lived. Both states below hard-skip, for the
same reason, in every case. What changes is only WHICH REASON is reported,
because the remedy differs and conflating them is what wasted the operator's
time:

    nested + path exists  -> live nested worktree -> re-home the agent
    nested + path missing -> recorded cwd is gone -> restart the pane

Design note, asserted below: existence does NOT gate dispatchability. If it
did, a just-removed nested tree would read as safe for as long as the directory
lingers, reintroducing the exact race the guard exists to close.

Usage:  python3 tests/unit/dispatch_nested_cwd_control.py
Exit 0 when every case behaves; non-zero with the failing cases named.
"""

import contextlib
import importlib.util
import io
import json
import os
import pathlib
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
DISPATCH = ROOT / "scripts" / "dispatch.py"

spec = importlib.util.spec_from_file_location("dispatch_mod", DISPATCH)
assert spec and spec.loader, "cannot load scripts/dispatch.py"
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

# #2112: `is_nested` is no longer a substring test -- it asks git which worktrees
# exist and whether the containing one sits inside a non-primary worktree. The
# fake `run` below would otherwise answer `git worktree list` with the herdr
# agent payload, leaving the worktree set EMPTY and every agent classified
# "not nested" -- which is exactly how this control failed on first run.
#
# So the fixture owns the worktree list too. `_FIXTURE_WORKTREES` is set per
# case by `parse()` and the cache is dropped, because the predicate memoises.
_FIXTURE_WORKTREES: list[str] = []


def reset_cache():
    mod._worktree_paths = None
    mod._primary_worktree = None


fails = []
passes = 0


def check(cond, label):
    global passes
    if cond:
        print(f"  PASS: {label}")
        passes += 1
    else:
        print(f"  FAIL: {label}")
        fails.append(label)


def parse(rows, worktrees=(), primary=None):
    """Run the real row->fleet classification against fixture rows.

    agents() shells out to the herdr binary; this substitutes its output so the
    parsing and classification under test is the shipped code, not a copy.

    #2112: `git worktree list` is answered from `worktrees` too, since the
    nested verdict is now derived from it rather than from the path string.
    """
    global _FIXTURE_WORKTREES
    original_run = mod.run
    _FIXTURE_WORKTREES = [os.path.realpath(w) for w in worktrees]
    reset_cache()
    payload = json.dumps({
        "result": {"agents": [
            {
                "name": r["name"],
                "pane_id": r.get("pane_id", ""),
                "agent_status": r.get("agent_status", ""),
                "foreground_cwd": r.get("foreground_cwd", ""),
            }
            for r in rows
        ]}
    })
    lines = []
    for w in _FIXTURE_WORKTREES:
        lines += [f"worktree {w}", "HEAD abc123", "branch refs/heads/fixture", ""]
    wt_out = "\n".join(lines) + "\n" if lines else ""

    def fake_run(cmd, cwd=None):
        if cmd[:2] == ["git", "worktree"]:
            return 0, wt_out, ""
        return 0, payload, ""

    mod.run = fake_run
    try:
        return mod.agents()
    finally:
        mod.run = original_run
        reset_cache()


def render(rep):
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        mod.render(rep)
    return buf.getvalue()


with tempfile.TemporaryDirectory() as td:
    # #2112: the nested verdict now comes from git's worktree list, so the fixture
    # must spell the chain out the way a real repo does. git lists the PRIMARY
    # first and every worktree as an equal entry -- there is no field marking one
    # nested -- so containment has to be REAL: each worktree inside the previous
    # one, exactly as `git worktree add` under an existing worktree produces.
    #
    #   cwd_root (primary)
    #     └── mid            a normal worktree at the shared location: NOT nested
    #           └── live_dir  a worktree inside a worktree: the documented hazard
    #
    # `mid` being a sibling of `live_dir` rather than its parent is the exact
    # mistake that made this control fail on first run: "inside another worktree"
    # is a claim about ancestry, not adjacency.
    cwd_root = pathlib.Path(td) / "worktree-x"
    mid = cwd_root / ".worktrees" / "mid"
    live_dir = mid / "hermes-live"
    live_dir.mkdir(parents=True, exist_ok=True)
    CHAINS = [str(cwd_root), str(mid), str(live_dir)]

    # The dead path is the same shape one level deeper and is absent from disk:
    # existence still does not decide the verdict, only the chain does.
    dead_root = pathlib.Path(td) / "never-created"
    dead_mid = dead_root / ".worktrees" / "mid"
    dead_dir = dead_mid / "hermes-gone"
    DEAD_CHAIN = [str(dead_root), str(dead_mid), str(dead_dir)]

    live = parse([{"name": "a", "pane_id": "p1", "agent_status": "idle",
                   "foreground_cwd": str(live_dir)}], worktrees=CHAINS)
    dead = parse([{"name": "b", "pane_id": "p2", "agent_status": "idle",
                   "foreground_cwd": str(dead_dir)}], worktrees=DEAD_CHAIN)

    # #2112 fixtures: an ordinary worktree at the shared `.worktrees/` location,
    # and an ordinary subdirectory of one. Neither is a hazard, and the substring
    # predicate called both nested.
    mid_src = mid / "src"
    mid_src.mkdir(parents=True, exist_ok=True)
    mid_agents = parse([
        {"name": "d", "pane_id": "p4", "agent_status": "idle",
         "foreground_cwd": str(mid)},
        {"name": "e", "pane_id": "p5", "agent_status": "idle",
         "foreground_cwd": str(mid_src)},
    ], worktrees=CHAINS)
    mid_agent, mid_subdir_agent = mid_agents[0], mid_agents[1]
    check(len(live) == 1 and len(dead) == 1, "one agent parsed per fixture")
    a, b = live[0], dead[0]

    # ── The guard is NOT weakened: both are nested ---------------------------
    check(a["nested"] is True, "a LIVE nested cwd is still classified nested")
    check(b["nested"] is True,
          "a MISSING nested cwd is STILL nested (the hard skip is not weakened)")

    # ── The two states are distinguishable -----------------------------------
    # Use .get() so a script WITHOUT the distinction reports named failures
    # rather than dying on a KeyError: against the pre-#2000 dispatch.py the
    # control must still say what is wrong, not just crash.
    check(a.get("cwd_missing") is False, "a LIVE nested cwd is not cwd_missing")
    check(b.get("cwd_missing") is True, "a MISSING nested cwd is flagged cwd_missing")
    check(a.get("cwd_missing") != b.get("cwd_missing"),
          "live vs missing are distinguishable by cwd_missing")

    # ── cwd_missing is scoped to nested agents only ---------------------------
    plain_missing = pathlib.Path(td) / "some" / "plain"  # absent, NOT nested
    c = parse([{"name": "c", "pane_id": "p3", "agent_status": "idle",
                "foreground_cwd": str(plain_missing)}], worktrees=CHAINS)[0]
    check(c["nested"] is False, "a non-nested cwd is not nested")
    check(c.get("cwd_missing") is False,
          "cwd_missing is only set for nested agents (a missing non-nested dir is not it)")

    # ── #2112: the false positive the substring test produced -----------------
    # `mid` is a worktree at the ordinary shared location `<repo>/.worktrees/<name>`
    # that GIT_WORKFLOW.md:156 documents. The old predicate,
    # `"/.worktrees/" in cwd`, called THIS nested, so every ordinary worktree in
    # the repo was skipped from dispatch as a hazard. So is `mid/src`: an
    # ordinary subdirectory of an agent's own worktree.
    #
    # Without these, reverting the predicate to the substring form passes the
    # whole control -- the #2000 hazard cases alone cannot tell the two rules
    # apart, since both report the innermost worktree as nested.
    check(mid_agent["nested"] is False,
          "an ordinary .worktrees/ worktree is NOT nested (the #2112 false positive)")
    check(mid_subdir_agent["nested"] is False,
          "a subdirectory of an ordinary worktree is NOT nested")
    check(mid_agent.get("cwd_missing") is False,
          "an ordinary worktree is not flagged cwd_missing either")
    check(not any(x["nested"] for x in mid_agents),
          "an ordinary worktree is NOT skipped from dispatch (capacity preserved)")

    # ── The SKIP LISTS are disjoint and cover every nested agent -------------
    fleet = [a, b, c]
    skipped_nested = [x["name"] for x in fleet if x["nested"] and not x.get("cwd_missing")]
    skipped_missing = [x["name"] for x in fleet if x["nested"] and x.get("cwd_missing")]
    check(skipped_nested == ["a"], "live nested agent lands in skipped_nested")
    check(skipped_missing == ["b"], "missing-cwd nested agent lands in skipped_cwd_missing")
    check(not (set(skipped_nested) & set(skipped_missing)),
          "the two skip lists do not overlap")
    check("c" not in skipped_nested and "c" not in skipped_missing,
          "a non-nested agent is in neither skip list")

    # ── Render distinguishes the two reasons, with the right remedy ----------
    # render() reads a fixed set of report keys; build a complete report rather
    # than guessing at them, so adding a key to render() cannot make this
    # control die on a KeyError before reaching the lines under test.
    out = render({
        "fleet": fleet, "idle_count": 0,
        "skipped_nested": skipped_nested,
        "skipped_cwd_missing": skipped_missing,
        "skipped_done": [], "excluded": [], "leases_live": {},
        "proposals": [], "covered": [], "unassigned": [], "needs_human": [],
    })
    print("    --- render output ---")
    for line in out.splitlines():
        print("      " + line)

    live_lines = [l for l in out.splitlines() if "live" in l and "SKIPPED" in l]
    miss_lines = [l for l in out.splitlines() if "MISSING" in l]
    check(len(live_lines) == 1, "exactly one SKIPPED line for the live nested agent")
    check(len(miss_lines) == 1, "exactly one SKIPPED line for the missing-cwd agent")
    check("re-home" in live_lines[0],
          "the live line names the correct remedy (re-home the agent)")
    check("restart" in miss_lines[0],
          "the MISSING line names the correct remedy (restart the pane)")
    check("re-home" not in miss_lines[0],
          "the MISSING line does NOT tell the operator to re-home a dead directory")

print()
if fails:
    print(f"dispatch-nested-cwd-control: {len(fails)} FAILED of {passes + len(fails)}")
    for f in fails:
        print(f"  - {f}")
    sys.exit(1)
print(f"dispatch-nested-cwd-control: all {passes} checks passed")
sys.exit(0)