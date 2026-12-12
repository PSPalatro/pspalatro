#!/usr/bin/env python3
"""Control for dispatch-time lease renewal (#2373, child of spec #2372).

Long waves expire mid-flight: a worker's 6-hour lease lapses while it is still
running, and the next dispatch treats the issue as free. The renewal hook lives
in the dispatcher at the pairing-output seam, where claim commands are already
emitted; the lease helper's claim/renew/release/status contract is unchanged.

The rule this control pins:

    re-pairing an issue to the SAME live agent identity that holds its lease
    renews instead of re-claiming; anything else keeps the claim path.

Both directions matter, because a one-directional test passes against a tool
that renews everything (handing another agent's live issue to a stranger) as
well as one that renews nothing (the defect):

  1. propose() re-pairing issue #N to the identity holding its live lease
     emits a `renew` command for that pair (visible in dispatch output).
  2. A live lease held by ANOTHER identity is never re-paired -- the safety
     rule ("never propose an issue that already has a live lease") is
     unchanged for strangers.
  3. An expired (or payload-less) lease re-claims instead of renewing -- lease
     durations and fail-closed reads are unchanged.
  4. execute() RUNS the renew for a renew pair, and a renewal failure (wrong
     owner, released lease) is loud and never prompts -- stale ownership must
     not masquerade as active work.

Hermetic like its siblings: no live gh/herdr/git remote is read. `run` raises
on any call, so an un-stubbed outside read fails the case instead of reaching
out. `held_leases`/`open_issues`/etc. are fixture lambdas; `issue_dirs` is
pure filesystem and `dt.in_flight_or_none` is stubbed clean.

Usage:  python3 tests/unit/dispatch_renew_control.py
Exit 0 when every case behaves; non-zero with the failing cases named.
"""

import datetime
import importlib.util
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
DISPATCH = ROOT / "scripts" / "dispatch.py"


def load():
    """Import dispatch.py without executing its main()."""
    spec = importlib.util.spec_from_file_location("dispatch_renew_mod", DISPATCH)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load {DISPATCH}")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


mod = load()

CLEAN_SCREEN = """
  Finished. Nothing to do.
> _
"""


def _iso(dt):
    return dt.strftime("%Y-%m-%dT%H:%M:%SZ")


def live_payload(session):
    now = datetime.datetime.now(datetime.timezone.utc).replace(microsecond=0)
    return {
        "session_id": session,
        "claimed_at": _iso(now - datetime.timedelta(hours=1)),
        "expires_at": _iso(now + datetime.timedelta(hours=5)),
    }


def dead_payload(session):
    return {
        "session_id": session,
        "claimed_at": "2026-09-30T00:23:09Z",
        "expires_at": "2026-09-30T06:23:09Z",
    }


def agent_row(name, status="idle"):
    return {"name": name, "pane_id": f"p-{name}", "status": status,
            "cwd": f"/tmp/{name}-pool", "nested": False, "cwd_missing": False}


def run_propose(fleet, leases, issues):
    """Run the REAL propose() against a fake fleet and fake leases.

    Every outside call propose() makes is stubbed for the duration and
    restored after, so a leak cannot make a later case pass for the wrong
    reason. `mod.run` raises: anything not stubbed is a failure, not a
    fallback to the live remote.
    """
    saved = {k: getattr(mod, k) for k in
             ("agents", "held_leases", "open_prs", "open_issues", "repo_root",
              "read_screen", "current_status", "run")}
    saved_dt = mod.dt.in_flight_or_none
    saved_landed = mod.already_landed
    mod.repo_root = lambda: "/tmp"
    mod.agents = lambda: list(fleet)
    mod.held_leases = lambda root: dict(leases)
    mod.open_prs = lambda root, n: []
    mod.open_issues = lambda root, limit: (list(issues), [])

    def _boom(cmd, cwd=None):
        raise AssertionError(f"live call in the renew control: {cmd}")

    mod.run = _boom
    mod.read_screen = lambda name, lines=60: CLEAN_SCREEN
    mod.current_status = lambda name: "idle"
    mod.dt.in_flight_or_none = lambda cwd: {
        "in_flight": False, "unknown": False, "unmerged": 0, "dirty": 0,
        "branch": "main", "repo": "fixture"}
    mod.already_landed = lambda root, issue, symbols=None: (
        False, "fixture: not landed")
    mod._worktree_paths = None
    mod._primary_worktree = None
    try:
        return mod.propose(None)
    finally:
        mod.dt.in_flight_or_none = saved_dt
        mod.already_landed = saved_landed
        for k, v in saved.items():
            setattr(mod, k, v)


def issue(n, body="Fix `src/thing.c` handling."):
    return {"number": n, "title": f"t{n}", "labels": [], "body": body}


CASES = []


def case(name):
    def deco(fn):
        CASES.append((name, fn))
        return fn
    return deco


@case("the lease verb is renew exactly when the holder is re-paired")
def _helper_truth_table():
    leases = {
        2401: {"payload": live_payload("agent-a")},   # live, held by agent-a
        2403: {"payload": live_payload("agent-x")},   # live, held by a stranger
        2405: {"payload": dead_payload("agent-a")},    # expired
        2406: {},                                      # claims ref, not a lease
    }
    assert mod.lease_op(2401, "agent-a", leases) == "renew"
    assert " renew " in mod.lease_cmd(2401, "agent-a", leases)
    assert mod.lease_op(2402, "agent-a", leases) == "claim"   # free issue
    assert " claim " in mod.lease_cmd(2402, "agent-a", leases)
    assert mod.lease_op(2403, "agent-a", leases) == "claim"   # stranger's lease
    assert mod.lease_op(2401, "agent-b", leases) == "claim"   # wrong pairing
    assert mod.lease_op(2405, "agent-a", leases) == "claim"   # expired renews nothing
    assert mod.lease_op(2406, "agent-a", leases) == "claim"   # no payload
    assert mod.lease_op(2401, "agent-a", {}) == "claim"        # no leases at all


@case("re-pairing to the holding identity emits renew")
def _propose_renews_holder():
    fleet = [agent_row("a")]
    leases = {2401: {"sha": "aaa", "payload": live_payload("agent-a")}}
    rep = run_propose(fleet, leases, [issue(2401)])
    assert len(rep["proposals"]) == 1, f"the holder must be re-paired: {rep['proposals']}"
    p = rep["proposals"][0]
    assert p["agent"] == "a" and p["issue"] == 2401, p
    assert p["lease_op"] == "renew", p
    assert p["claim_cmd"] == "bash scripts/issue-lease.sh renew 2401 agent-a", p["claim_cmd"]


@case("a free issue paired beside a renew pair still claims")
def _propose_claim_beside_renew():
    """Non-vacuity in both directions: the renew must not leak onto the next
    pair, and a run that renews must still claim what is actually free."""
    fleet = [agent_row("a"), agent_row("b")]
    leases = {2401: {"sha": "aaa", "payload": live_payload("agent-a")}}
    rep = run_propose(fleet, leases, [issue(2401), issue(2402)])
    by_issue = {p["issue"]: p for p in rep["proposals"]}
    assert set(by_issue) == {2401, 2402}, f"both issues must pair: {rep['proposals']}"
    assert by_issue[2401]["lease_op"] == "renew", by_issue[2401]
    assert by_issue[2402]["lease_op"] == "claim", by_issue[2402]
    assert " claim " in by_issue[2402]["claim_cmd"], by_issue[2402]["claim_cmd"]
    assert by_issue[2402]["agent"] == "b", by_issue[2402]


@case("a lease held by another identity is never re-paired")
def _propose_stranger_lease_untouched():
    fleet = [agent_row("a")]
    leases = {2403: {"sha": "bbb", "payload": live_payload("agent-x")}}
    rep = run_propose(fleet, leases, [issue(2403), issue(2404)])
    paired = {p["issue"] for p in rep["proposals"]}
    assert 2403 not in paired, f"a stranger's live lease must stay excluded: {rep['proposals']}"
    assert 2404 in paired, f"the control is vacuous -- nothing paired: {rep['proposals']}"
    assert rep["proposals"][0]["lease_op"] == "claim", rep["proposals"][0]


@case("an expired lease re-claims instead of renewing")
def _propose_expired_claims():
    fleet = [agent_row("a")]
    leases = {2405: {"sha": "ccc", "payload": dead_payload("agent-a")}}
    rep = run_propose(fleet, leases, [issue(2405)])
    assert len(rep["proposals"]) == 1, f"an expired lease frees the issue: {rep['proposals']}"
    p = rep["proposals"][0]
    assert p["lease_op"] == "claim", p
    assert " claim " in p["claim_cmd"], p["claim_cmd"]


# ---- execute(): the renew must RUN, and a failed one must be loud --------

def renew_proposal(op="renew"):
    p = {"agent": "a", "issue": 2401, "title": "t2401", "warnings": [],
         "lease_identity": "agent-a", "worktree": "/tmp",
         "claim_cmd": f"bash scripts/issue-lease.sh {op} 2401 agent-a"}
    if op is not None:
        p["lease_op"] = op
    return p


def run_execute(proposals, renew_rc=0, renew_err="OK: issue #2401 lease renewed by agent-a"):
    """Run the REAL execute() with a stubbed lease/prompt/remote.

    Returns (dispatched_count, stdout_text, calls). `calls` holds every argv
    handed to run(), so the case can see WHICH lease verb actually ran.
    """
    import contextlib
    import io
    calls = []
    prompted = []

    def fake_run(cmd, cwd=None):
        calls.append(cmd)
        if cmd[:3] == ["herdr", "agent", "prompt"]:
            prompted.append(cmd[3])
            return 0, "", ""
        if cmd[:4] == ["bash", "scripts/issue-lease.sh", "renew", "2401"]:
            return renew_rc, ("" if renew_rc == 0 else renew_err), ""
        if "claim" in cmd:
            return 0, "OK", ""
        if cmd[:2] == ["git", "ls-remote"]:
            return 0, "aaa111\trefs/heads/main\n", ""
        return 0, "", ""

    saved = {k: getattr(mod, k) for k in ("run", "current_status", "read_screen")}
    mod.run = fake_run
    mod.current_status = lambda name: "idle"
    mod.read_screen = lambda name, lines=60: CLEAN_SCREEN
    buf = io.StringIO()
    try:
        with contextlib.redirect_stdout(buf):
            n = mod.execute({"proposals": list(proposals)})
    finally:
        for k, v in saved.items():
            setattr(mod, k, v)
    return n, buf.getvalue(), calls, prompted


@case("execute runs renew for a renew pair and prompts")
def _execute_renews():
    n, out, calls, prompted = run_execute([renew_proposal("renew")])
    renew_argv = ["bash", "scripts/issue-lease.sh", "renew", "2401", "agent-a"]
    assert renew_argv in calls, f"execute must RUN renew, ran: {calls}"
    assert not any(c[:3] == ["bash", "scripts/issue-lease.sh", "claim"] and "2401" in c
                   for c in calls), f"a renew pair must not claim: {calls}"
    assert prompted == ["a"], f"the holder must be prompted after a good renew: {prompted}"
    assert "renewed as agent-a" in out, f"the output must say renewed:\n{out}"
    assert n == 1, f"one pair dispatched, got {n}"


@case("a failed renewal is loud and never prompts")
def _execute_renew_failure_loud():
    """The wrong-owner/released case: renewal failure must surface at dispatch
    time, never as a silent skip -- and the agent must NOT be prompted into
    work it does not own."""
    n, out, calls, prompted = run_execute(
        [renew_proposal("renew")], renew_rc=1,
        renew_err="FAIL: issue #2401 claimed by agent-x -- not yours")
    assert not prompted, f"a failed renew must never prompt: {prompted}"
    assert n == 0, f"nothing dispatched, got {n}"
    assert "renew" in out and "FAIL" in out, f"the failure must name renew loudly:\n{out}"
    assert "#2401" in out, f"the failure must name the issue:\n{out}"
    assert "agent-x" in out or "not yours" in out or "wrong owner" in out, (
        f"the failure must carry the lease's own words:\n{out}")
    assert "status 2401" in out, f"the failure must say how to verify:\n{out}"


@case("a pair without lease_op still claims")
def _execute_legacy_claims():
    """Backward compat: proposals built before #2373 (no `lease_op` key, as in
    every existing control) keep the claim path -- a missing key must never
    become a renew."""
    p = renew_proposal(None)
    assert "lease_op" not in p
    n, out, calls, prompted = run_execute([p])
    assert ["bash", "scripts/issue-lease.sh", "claim", "2401", "agent-a"] in calls, calls
    assert prompted == ["a"], prompted
    assert n == 1, n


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
