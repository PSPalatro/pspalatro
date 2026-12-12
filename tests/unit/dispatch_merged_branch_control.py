#!/usr/bin/env python3
"""Control for #2174: the END-TO-END dispatcher behaviour.

`check_dispatch_worktree.py` proves `delivered_by_mainline()` answers correctly.
This proves the DISPATCHER uses it: an agent whose branch was delivered by a
merged PR must be PROPOSED work, and an agent whose branch was not must be
BLOCKED with a reason.

Reverting control: replace the `delivered_by_mainline(...)` call with
`(False, ...)` in scripts/dispatch.py and this must fail with the delivered
agent excluded -- that is how this control was run.
"""
import importlib.util
import json
import pathlib
import sys
import types

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
path = sys.argv[1] if len(sys.argv) > 1 else str(ROOT / "scripts" / "dispatch.py")
spec = importlib.util.spec_from_file_location("d", path)
d = importlib.util.module_from_spec(spec)
spec.loader.exec_module(d)

# Two idle agents, both in real worktrees, both holding an unmerged commit:
#   h2's branch was DELIVERED by merged PR #2145
#   j2's branch was NOT delivered
DELIVERED_TREE = str(ROOT / "tests" / "unit" / "fixtures" / "delivered")
HELD_TREE = str(ROOT / "tests" / "unit" / "fixtures" / "held")

FACTS = {
    DELIVERED_TREE: {"repo": "/repo", "branch": "b/delivered", "dirty": 0,
                     "unmerged": 2, "unknown": False, "in_flight": True},
    HELD_TREE: {"repo": "/repo", "branch": "b/held", "dirty": 0,
                "unmerged": 1, "unknown": False, "in_flight": True},
}
DELIVERED = {DELIVERED_TREE: True, HELD_TREE: False}


def fake_run(cmd, cwd=None):
    if cmd[:3] == ["herdr", "agent", "list"]:
        agents = [{"name": "merged-agent", "agent_status": "idle", "cwd": DELIVERED_TREE},
                  {"name": "busy-agent", "agent_status": "idle", "cwd": HELD_TREE}]
        return 0, json.dumps({"result": {"agents": agents}}), ""
    if cmd[:3] == ["gh", "issue", "list"]:
        issues = [{"number": 3001, "title": "[tooling] free issue", "labels": [], "body": ""},
                  {"number": 3002, "title": "[tooling] second free issue", "labels": [],
                   "body": ""}]
        return 0, json.dumps(issues), ""
    if cmd[:2] == ["gh", "pr"]:
        return 0, "[]", ""
    return 0, "", ""


d.run = fake_run
d.repo_root = lambda: str(ROOT)
d.dt = types.SimpleNamespace(
    in_flight_or_none=lambda cwd: FACTS.get(cwd),
    delivered_by_mainline=lambda cwd: (DELIVERED.get(cwd, False),
                                       "control: merged PR" if DELIVERED.get(cwd)
                                       else "control: no merged PR"),
)
d.BRANCH_REF = "github/main"
# A screen that parses clean. Without this both agents land in
# skipped_screen_unreadable and never reach the in-flight gate at all, which
# would make this control pass or fail for a reason unrelated to #2174.
d.read_screen = lambda name, lines=60: f"{name}: ready"

rep = d.propose(None)
proposed = [p["issue"] for p in rep["proposals"]]
# propose() reports held agents under `unassigned`, not `blocked` -- read the key
# the function actually returns, or this control asserts against nothing.
unassigned = rep.get("unassigned", [])
reasons = {u["why"] for u in unassigned}

print("PROPOSED=%s" % proposed)
print("PAIRED=%s" % [(p["agent"], p["issue"]) for p in rep["proposals"]])
for r in sorted(reasons):
    print("UNASSIGNED: %s" % r)

fail = False

# The bug: an agent whose work is merged is excluded from all new work.
if not proposed:
    print("FAIL: nothing was proposed -- the merged agent is still excluded (#2174)")
    fail = True
elif not any(p["agent"] == "merged-agent" for p in rep["proposals"]):
    print("FAIL: the merged agent was not paired with work (#2174 is still present)")
    fail = True
else:
    print("OK: the agent whose work was merged was given work")

# And the guard must not have gone with it.
if not any("busy-agent" in w for w in reasons):
    print("FAIL: the genuinely unmerged agent was NOT excluded -- the guard regressed")
    fail = True
else:
    print("OK: the unmerged agent is still held, with a reason")

print("RESULT=%s" % ("PASS" if not fail else "FAIL"))
sys.exit(1 if fail else 0)