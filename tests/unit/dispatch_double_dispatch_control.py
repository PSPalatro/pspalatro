"""Regression test: dispatch.py must not prompt one agent twice (#1966).

Run: python3 tests/unit/dispatch_double_dispatch_control.py
Exit: 0 = one prompt and no orphan, 1 = the double-dispatch bug is back.

Control for the dispatch.py double-dispatch fix (#1966).

execute() is called with TWO proposals for the SAME agent — the shape that
orphaned #1966 and #1979 on 2026-10-01. The fake agent flips to `working` when
prompted, because a real one does, and a second prompt REDIRECTS the turn in
flight rather than queueing behind it.

Expected with the fix:  the agent is prompted ONCE and the second proposal is
skipped with a reason.
Expected with the guard reverted:  the agent is prompted TWICE and the first
issue is silently orphaned.

The path defaults to this repository's own scripts/dispatch.py, so the test is
self-contained; pass a second copy to check whether a variant still double-
dispatches (that is how the reverting control was run).
"""
import importlib.util
import json
import pathlib
import sys

path = sys.argv[1] if len(sys.argv) > 1 else str(
    pathlib.Path(__file__).resolve().parent.parent.parent / "scripts" / "dispatch.py"
)
spec = importlib.util.spec_from_file_location("d", path)
d = importlib.util.module_from_spec(spec)
spec.loader.exec_module(d)

STATE = {"a": "idle"}
prompted = []


def fake_run(cmd, cwd=None):
    if cmd[:3] == ["herdr", "agent", "list"]:
        agents = [{"name": "a", "agent_status": STATE["a"]}]
        return 0, json.dumps({"result": {"agents": agents}}), ""
    if cmd[:3] == ["herdr", "agent", "prompt"]:
        prompted.append(cmd[4])          # cmd = herdr agent prompt <name> <text>
        STATE["a"] = "working"            # a real agent starts working
        return 0, "", ""
    if "claim" in cmd:
        return 0, "OK", ""
    return 0, "", ""


d.run = fake_run


def mk(issue):
    return {
        "agent": "a",
        "issue": issue,
        "title": "t%d" % issue,
        "warnings": [],
        "lease_identity": "a",
        "worktree": "/tmp",
    }


d.execute({"proposals": [mk(1979), mk(1976)]})

print("PROMPTED_COUNT=%d" % len(prompted))
print("ORPHANED=%s" % (1979 if len(prompted) == 2 else "none"))

# Two proposals for one agent must produce ONE prompt. A second prompt does not
# queue behind the first -- it REDIRECTS the turn in flight, so the agent works
# the later issue and the earlier one is left leased with nothing running on
# it. That orphan is invisible: the lease is held, the agent is busy, and no
# step of the dispatcher reports a failure.
if len(prompted) != 1:
    print("FAIL: %d prompts for one agent; #%s was orphaned"
          % (len(prompted), prompted[0] if prompted else "?"))
    raise SystemExit(1)
print("OK: one prompt, no orphan")
raise SystemExit(0)
