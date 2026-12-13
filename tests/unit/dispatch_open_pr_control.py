"""Regression test: dispatch.py must skip an issue that already has an open PR (#1980).

Run: python3 tests/unit/dispatch_open_pr_control.py
Exit: 0 = covered issue skipped with a reason, 1 = the duplicate is back.

Control for the dispatch.py open-PR guard (#1980).

The bug, on 2026-10-01: with 10 idle agents and 4 free issues, the proposal
paired #1829 and #1964 while PR #1972 was open and unmerged against both. Lease
state could not see it -- the agent that delivered a PR releases its lease, so
the issue reads as free. Re-dispatching it produces a second PR for the same
work, which is the duplicate-dispatch case AGENTS.md describes.

Two things are asserted, and the second is the one that matters:

  1. #1964 (covered by an open PR) is NOT in the proposals.
  2. the skip is REPORTED, naming PR #1972, and still prints a claim command.

(2) is separate because a silent skip is indistinguishable from a filter that
matched nothing -- the reason the duplicate was caught by hand on the night.

The control direction: pass a copy of dispatch.py with `open_prs` reverted to
`return []` and this test must fail with the covered issue back in the
proposals. That is how the reverting control was run.

`--search` matches the PR BODY as well as the title, which is the point: one PR
covering two issues must report for both. The stub below reproduces that by
matching the body, not the title.
"""
import importlib.util
import pathlib
import sys

path = sys.argv[1] if len(sys.argv) > 1 else str(
    pathlib.Path(__file__).resolve().parent.parent.parent / "scripts" / "dispatch.py"
)
spec = importlib.util.spec_from_file_location("d", path)
d = importlib.util.module_from_spec(spec)
spec.loader.exec_module(d)

# #1964 is covered by open PR #1972; #1965 is not covered by anything.
PR_BODIES = {
    1972: "Fixes #1964\n\nAlso closes #1968 in the same change.\n",
}


def fake_run(cmd, cwd=None):
    if cmd[:3] == ["herdr", "agent", "list"]:
        agents = [{"name": "a", "agent_status": "idle"},
                  {"name": "b", "agent_status": "idle"}]
        return 0, __import__("json").dumps({"result": {"agents": agents}}), ""
    if cmd[:3] == ["gh", "issue", "list"]:
        issues = [{"number": 1964, "title": "[audio] covered by an open PR",
                   "labels": [], "body": ""},
                  {"number": 1965, "title": "[docs] genuinely free",
                   "labels": [], "body": ""}]
        return 0, __import__("json").dumps(issues), ""
    if cmd[:2] == ["gh", "pr"]:
        term = cmd[cmd.index("--search") + 1]
        # Match the BODY as well as the title -- that is gh's real --search
        # behaviour and the reason the check catches a PR covering two issues.
        hits = [{"number": n} for n, body in PR_BODIES.items()
                if term in body or term == str(n)]
        return 0, __import__("json").dumps(hits), ""
    return 0, "", ""


d.run = fake_run
d.repo_root = lambda: "/tmp"          # otherwise it shells out to real git

rep = d.propose(None)
proposed = [p["issue"] for p in rep["proposals"]]
covered = {c["issue"]: c for c in rep.get("covered", [])}

print("PROPOSED=%s" % proposed)
print("COVERED_SKIPPED=%s" % sorted(covered))

fail = False

if 1964 in proposed:
    print("FAIL: #1964 has open PR #1972 but was still proposed to an agent")
    fail = True

if 1964 not in covered:
    print("FAIL: the skip was not reported -- a silent skip is "
          "indistinguishable from a filter that matched nothing")
    fail = True
else:
    c = covered[1964]
    if 1972 not in c["prs"]:
        print("FAIL: the skip does not name the covering PR: %r" % c["prs"])
        fail = True
    elif "claim" not in c.get("claim_cmd", ""):
        print("FAIL: the skip is not actionable by hand (no claim command)")
        fail = True

# The genuinely-free issue must still be dispatchable: the guard skips covered
# work, it does not empty the pool.
if 1965 not in proposed:
    print("FAIL: #1965 has no open PR and must still be dispatched")
    fail = True

if fail:
    raise SystemExit(1)
print("OK: covered issue skipped with a reason, free issue still dispatched")
raise SystemExit(0)