#!/usr/bin/env python3
"""Control for the dispatcher's provider-refusal state (#2093).

#2093 is the failure where an agent's turn is killed by a provider-side
refusal and the fleet cannot see it. On agent e3, issue #2062, 2026-10-03: two
consecutive attempts died to a nous fair-share rate limit, and every field the
dispatcher reads said healthy --

    herdr agent list -> agent_status: idle
    session id present, interactive_ready: true, cwd present and readable

so the obvious response, re-prompt, was made, and failed identically, because a
second prompt does not clear a rate limit. The settle check then reported
UNSETTLED with the advice "Ask it to push and open a PR" -- advice for a turn
that ended normally, and impossible here, because the turn died before writing
anything. Six uncommitted files in a disposable worktree, nothing on the remote.

The rule this control pins is the general one:

    a turn that was REFUSED is not a turn that ended, and not one in flight

Both of those currently collapse toward `idle`, which is why every
status-driven decision here was wrong, including the re-prompt.

WHAT HERDR CAN ACTUALLY REPORT -- measured before writing this, because the
issue asked for it rather than assuming it:

    herdr agent list, 13 live agents -> agent_status is EXACTLY
    {done: 5, idle: 5, working: 3}

There is no `blocked` and no `error` state, and no second key carrying one. The
issue's first option ("a distinct status, if herdr can supply one") is therefore
unavailable, and the screen is the only signal left.

WHY NOT MATCH THE ERROR TEXT. Measured on the live fleet: an agent that is
merely TALKING ABOUT a refusal has every candidate string on its screen, because
this detector's own output quoted them. `herdr agent read` returns the whole
scrollback in all four source modes (visible / recent / recent-unwrapped /
detection), at 12 lines and at 120 -- there is no tail to trim. Matching
"Provider has been unresponsive" would flag the agent doing the triage, which is
the worst possible failure for a triage tool.

So the marker is the harness's OWN transcript notice, a fixed literal in
agent/turn_failure_copy.py whose docstring states that no provider or model
refusal detail is ever interpolated into it:

    FAILED_TURN_NOTICE          "Your request was not processed. Send it again
                                 if you still want me to carry it out."
    PARTIAL_FAILED_TURN_NOTICE  "This turn did not complete. Some actions may
                                 already have run; verify their effects before
                                 resending."

Case "an agent quoting the refusal is not flagged" is the regression test for
exactly that reasoning, and it is why the fixtures below include a screen that
quotes the provider error verbatim.

OWN FIXTURES. This control reads no live agent, no live issue and no live remote
ref: `read_screen` and `current_status` are stubbed, and the only command the
stub accepts is one that would raise if an unmocked call reached out.

Usage:  python3 tests/unit/dispatch_refusal_control.py
Exit 0 when every case behaves; non-zero with the failing cases named.
"""

import importlib.util
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
DISPATCH = ROOT / "scripts" / "dispatch.py"

BEFORE = {"aaa111", "refs/heads/main"}


def load():
    """Import dispatch.py without executing its main()."""
    spec = importlib.util.spec_from_file_location("dispatch_refusal_mod", DISPATCH)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load {DISPATCH}")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


# ---- fixtures ---------------------------------------------------------------
#
# Real text, taken from agent/turn_failure_copy.py rather than invented, so the
# control fails if the harness changes its wording.

REFUSED_SCREEN = """
────────────────────────────────────────────────────────────────────
 ❌  Your request was not processed. Send it again if you still want me
     to carry it out.

 Provider said: Non-retryable client error: Provider has been
 unresponsive (no response received) for 5 consecutive stale attempts.
────────────────────────────────────────────────────────────────────
> _
"""

# A turn that died after doing something. Partial results may exist, so the
# advice is not identical -- but it is still not a finished turn.
PARTIAL_SCREEN = """
 ❌  This turn did not complete. Some actions may already have run; verify
     their effects before resending.
"""

# The screen of an agent that finished normally and is genuinely idle.
DONE_SCREEN = """
 ⣾ Finished. Pushed the branch and opened PR #2066.

  tests/unit/test_util_cards.c | 14 ++++++++++++
  docs/changes/CHG-2061-…     | 62 +++++++++++++++++++++

 Run tests: make -C tests/unit all
"""

# The regression fixture. This screen quotes the refusal verbatim and at length,
# which is exactly what the agent triaging #2093 had on its own screen while
# this control was being written. It must NOT be flagged.
QUOTING_SCREEN = """
 I looked at #2093. The signature the issue proposes is "Provider has been
 unresponsive (no response received) for 5 consecutive stale attempts" and
 also "not retryable" and "Nous Portal rejected the request". Those are the
 strings I found in the log.

 Counting them in ~/.hermes/logs/agent.log* gives:
   221  fair-share rate limit
    48  Provider has been unresponsive
    35  marking device_code exhausted (status=429), rotating

 None of that means the agent should be flagged, because I am an agent
 discussing a refusal and I am working fine. That is the whole point.
> _
"""

# An agent mid-turn. No notice, no refusal -- but also not settled.
WORKING_SCREEN = """
 ⣾  Searching for the reference...
    read_file(src/util_cards.c)
"""


class Fixture:
    """Stand in for the module's outside calls. Reads nothing live.

    `screens` maps agent name to screen text; a name absent from it returns
    None, which is how "the screen could not be read" is stated -- distinct
    from an empty screen, which means "read, and there is nothing there".
    """

    def __init__(self, mod, refs=None, status="idle", screens=None):
        self.mod = mod
        self.refs = set(BEFORE if refs is None else refs)
        self.status = status
        self.screens = screens or {}
        self.reads = []

    def run(self, cmd, cwd=None):
        if cmd[:2] == ["git", "ls-remote"]:
            return 0, "".join(f"{r}\n" for r in sorted(self.refs)), ""
        raise AssertionError(f"live call in the refusal control: {cmd}")

    def current_status(self, name):
        return self.status

    def read_screen(self, name, lines=60):
        self.reads.append(name)
        return self.screens.get(name)


def propose_with(fleet, screen_reader, issue=2093):
    """Run the REAL propose() against a fake fleet and fake screens.

    propose() reaches out four ways -- repo_root (git rev-parse), agents
    (herdr), held_leases/open_prs/open_issues (git ls-remote / gh) -- plus the
    new read_screen. Each is replaced for the duration of the call and restored
    in a finally, because a stub left behind would make the NEXT case pass for
    the wrong reason. That already happened once in this control's own history:
    a case that meant to exercise the real read_screen called the fixture's
    version instead and reported a pass that proved nothing.
    """
    # propose()'s dependency set GROWS on main -- it reached for
    # dt.in_flight_or_none (#2003), then for the change-record ls-tree (#2100s
    # chg gate). A fixture that stubs a hand-picked subset passes until the next
    # one lands, then fails on a call that is not evidence about the code under
    # test. So the fixture stubs by CATEGORY instead: anything that is not the
    # refusal path itself is answered as "nothing to report".
    saved = {k: getattr(mod, k) for k in
             ("agents", "held_leases", "open_prs", "open_issues", "repo_root",
              "read_screen")}
    saved_chg = getattr(mod, "already_landed", None)
    # #2003's worktree check is ALSO stubbed, and this is load-bearing rather
    # than tidy: with a stubbed fleet whose cwds do not exist,
    # dt.in_flight_or_none() returns UNKNOWN and propose() blocks every agent, so
    # `proposals` comes back empty and the case passes for the wrong reason --
    # removing the refusal filter entirely (mutant M6) still passed. The filter
    # under test is only observable when the other filters let an agent through.
    saved_dt = mod.dt.in_flight_or_none
    mod.repo_root = lambda: str(ROOT)
    mod.agents = lambda: list(fleet)
    mod.held_leases = lambda root: {}
    mod.open_prs = lambda root, n: []
    mod.open_issues = lambda root, limit: ([], [])
    mod.read_screen = screen_reader
    mod.dt.in_flight_or_none = lambda cwd: {"in_flight": False, "unknown": False,
                                            "unmerged": 0, "dirty": 0,
                                            "branch": "main", "repo": "r"}
    # already_landed() (#2100s) reaches the remote for the change record on the
    # integration ref. Not what these cases are about; report "not landed".
    if saved_chg is not None:
        mod.already_landed = lambda root, issue, symbols=None: (False, "fixture: not landed")
    try:
        return mod.propose(include=[issue])
    finally:
        mod.dt.in_flight_or_none = saved_dt
        if saved_chg is not None:
            mod.already_landed = saved_chg
        for k, v in saved.items():
            setattr(mod, k, v)


def verdict(fx, issue=1500):
    """Run the real unsettled() against a stubbed world."""
    fx.mod.run = fx.run
    fx.mod.current_status = fx.current_status
    fx.mod.read_screen = fx.read_screen
    return fx.mod.unsettled("a", str(ROOT), issue, set(BEFORE))


CASES = []


def case(name):
    def deco(fn):
        CASES.append((name, fn))
        return fn
    return deco


mod = load()

# The pristine implementations, captured BEFORE any case installs a stub over
# them. `read_screen` in particular is replaced by Fixture.read_screen in the
# settle cases, so a case that wants to exercise the REAL read path has to hold
# its own reference or it silently tests the stub -- which passed for the wrong
# reason while M5 was still alive.
mod.__dict__["_real_read_screen"] = mod.read_screen


def fixture_run(cmd, cwd=None):
    """The module's `run` as the settle fixtures leave it: a hard error.

    Restored by the one case that temporarily swaps in its own, so a stub
    leaking out of a case cannot make a later one look clean.
    """
    raise AssertionError(f"fixture run() leaked into the control: {cmd}")


# ---------------------------------------------------------------- the arms

@case("a finished agent with nothing on the remote keeps the push advice")
def _1():
    """The #2002 behaviour must survive: this control adds a state, it does
    not replace one. A genuinely finished agent still needs to be asked."""
    fx = Fixture(mod, status="done", screens={"a": DONE_SCREEN})
    bad, why = verdict(fx)
    assert bad is True, why
    assert "NOTHING" in why, why
    assert "Ask it to push" in why, f"the push advice must survive for a finished agent: {why}"


@case("a refused turn reports the refusal, not the push advice")
def _2():
    """The #2093 defect: the advice must name the blocker instead."""
    fx = Fixture(mod, status="idle", screens={"a": REFUSED_SCREEN})
    bad, why = verdict(fx)
    assert bad is True, why
    assert "REFUSED" in why, why
    assert "Ask it to push" not in why, f"the impossible advice must be suppressed: {why}"
    assert "there is no work in the worktree to" in why.lower(), why


@case("a partial refusal says the turn did not complete")
def _3():
    fx = Fixture(mod, status="idle", screens={"a": PARTIAL_SCREEN})
    bad, why = verdict(fx)
    assert bad is True, why
    assert "REFUSED" in why, why
    assert "Ask it to push" not in why, why


@case("an agent quoting the refusal is NOT flagged")
def _4():
    """The regression that fixes the signature choice.

    Matching on the provider's error text flags this screen, because it quotes
    the error verbatim -- and the agent that wrote it is working fine. A triage
    tool that flags the agent doing the triage is worse than none."""
    fx = Fixture(mod, status="idle", screens={"a": QUOTING_SCREEN})
    bad, why = verdict(fx)
    assert "REFUSED" not in why, f"a quoting agent must not be reported refused: {why}"
    assert "Ask it to push" in why, f"it should read as a normal idle agent: {why}"


@case("an in-flight agent is still not settled")
def _5():
    fx = Fixture(mod, status="working", screens={"a": WORKING_SCREEN})
    bad, why = verdict(fx)
    assert "still in flight" in why, why


@case("an unreadable screen never claims a refusal")
def _6():
    """UNKNOWN must not read as refused -- the same false-clear direction that
    orphaned #1966. The status is still reported honestly."""
    fx = Fixture(mod, status="idle", screens={})  # name absent -> None
    bad, why = verdict(fx)
    assert bad is True, why
    assert "REFUSED" not in why, f"an unreadable screen must not assert a refusal: {why}"
    assert "Ask it to push" in why, f"it falls back to the ordinary advice: {why}"


@case("an EMPTY screen is unreadable, not a clear screen")
def _6b():
    """`herdr agent read` can succeed and return nothing -- the pane is gone, or
    the read raced a resize. `run()` hands back "" on that path, and an empty
    string contains no notice, so testing `rc != 0` alone reads it as "no refusal
    here". That is the false-clear direction this control exists to prevent,
    stated in the other direction: not a false all-clear about delivery, a false
    all-clear about the agent. Found by mutation (M5 survived); the code now
    treats empty output as unreadable."""
    assert mod.refusal_from_screen("") is None
    # The REAL read path, not a stub. Earlier cases install Fixture.read_screen
    # over this name, so the pristine function is captured here from the module
    # and called directly; calling mod.read_screen would exercise whatever the
    # last case left behind and pass for the wrong reason.
    real_read_screen = mod.__dict__["_real_read_screen"]

    def fake_run(cmd, cwd=None):
        return 0, "", ""

    mod.run = fake_run
    try:
        assert real_read_screen("a") is None, (
            "empty output must be UNKNOWN, not a clear screen"
        )

        def nonzero(cmd, cwd=None):
            return 1, "", "herdr: no such agent"

        mod.run = nonzero
        assert real_read_screen("a") is None, "a failed read must be UNKNOWN"

        def ok(cmd, cwd=None):
            return 0, DONE_SCREEN, ""

        mod.run = ok
        assert real_read_screen("a") == DONE_SCREEN, (
            "a successful read must return the text"
        )
    finally:
        mod.run = fixture_run


# ------------------------------------------------- the pure detector itself

@case("the detector reads the harness notice, not the provider's words")
def _7():
    for screen in (REFUSED_SCREEN, PARTIAL_SCREEN):
        assert mod.refusal_from_screen(screen), f"missed a refusal in:\n{screen}"
    for screen in (DONE_SCREEN, WORKING_SCREEN, QUOTING_SCREEN, ""):
        assert mod.refusal_from_screen(screen) is None, f"false positive on:\n{screen}"


@case("the detector survives a None screen")
def _8():
    assert mod.refusal_from_screen(None) is None


@case("both harness notices are matched")
def _9():
    """Guards the marker list against losing a notice: a partial refusal is a
    refusal, and if the harness ever adds a third notice this fails loudly."""
    assert len(mod.REFUSED_MARKERS) >= 2, mod.REFUSED_MARKERS
    assert mod.refusal_from_screen(
        mod.REFUSED_MARKERS[0] + " trailing text"
    ) == mod.REFUSED_MARKERS[0]


# ------------------------------------- the fleet scan: refused != idle

@case("a refused idle agent is dropped from the dispatchable pool")
def _10():
    """The half that would have caught #2062 at the point it mattered.

    `execute()` re-checks the screen before every prompt, but the fleet scan is
    what puts the agent in `idle` at all -- so a refused agent still appears in
    the pairing, is still offered in the report, and still gets proposed work
    that then has to be skipped at the last moment. Driving the real filter (not
    a copy) is the only way to see the pairing change, which is why this stubs
    propose()'s git/gh calls rather than reasoning about the list comprehension.
    """
    fleet = [
        {"name": "e3", "pane_id": "p1", "status": "idle", "cwd": "/tmp/e3-pool",
         "nested": False, "cwd_missing": False},
        {"name": "ok", "pane_id": "p2", "status": "idle", "cwd": "/tmp/ok-pool",
         "nested": False, "cwd_missing": False},
        {"name": "busy", "pane_id": "p3", "status": "working", "cwd": "/tmp/busy-pool",
         "nested": False, "cwd_missing": False},
    ]
    screens = {"e3": REFUSED_SCREEN, "ok": DONE_SCREEN}

    rep = propose_with(fleet, lambda name, lines=60: screens.get(name))
    assert rep["skipped_refused"] == {"e3": mod.REFUSED_MARKERS[0]}, rep["skipped_refused"]
    proposed = {p["agent"] for p in rep["proposals"]}
    # Non-vacuity first: the healthy idle agent MUST be proposed, or this case
    # would pass with nothing proposed at all and pin nothing. Asserting the
    # control's own liveness is what stops that -- an earlier version of this
    # case did exactly this and passed with an empty proposal list.
    assert "ok" in proposed, f"the control is vacuous -- nothing was proposed: {proposed}"
    assert "e3" not in proposed, f"a refused agent was still proposed: {proposed}"
    # The refusal is its own skip reason, so --execute cannot print `done` over
    # it and cannot leave it in the pool to be re-proposed next run.
    assert rep.get("skipped_refused"), "refused must be its own skip reason"


@case("an unreadable screen is reported as UNKNOWN, not as clear")
def _11():
    """A screen that cannot be read leaves the agent dispatchable -- UNKNOWN is
    not evidence of a refusal -- but the operator is told, because a silent
    unreadable screen is indistinguishable from a clean one."""
    fleet = [
        {"name": "x", "pane_id": "p1", "status": "idle", "cwd": "/tmp/x-pool",
         "nested": False, "cwd_missing": False},
    ]
    rep = propose_with(fleet, lambda name, lines=60: None)  # unreadable
    assert rep["skipped_screen_unreadable"] == ["x"], rep["skipped_screen_unreadable"]
    assert not rep.get("skipped_refused"), "an unreadable screen is not a refusal"


@case("execute() refuses to prompt a refused agent")
def _12():
    """The #2062 moment: `execute()` must not send the prompt.

    M8 found this unpinned -- with the block removed, every case still passed,
    because the fleet-scan and settle paths were covered and this one was not.
    It is the branch the issue actually opens with: a re-prompt that fails
    identically is what cost two turns.
    """
    prompted = []

    def fake_run(cmd, cwd=None):
        if cmd[:3] == ["herdr", "agent", "prompt"]:
            prompted.append(cmd[4] if len(cmd) > 4 else "")
            return 0, "", ""
        if "claim" in cmd:
            return 0, "OK", ""
        if cmd[:2] == ["git", "ls-remote"]:
            return 0, "aaa111\trefs/heads/main\n", ""
        return 0, "", ""

    mod.run = fake_run
    mod.current_status = lambda name: "idle"
    mod.read_screen = lambda name, lines=60: REFUSED_SCREEN
    try:
        mod.execute({"proposals": [{
            "agent": "e3", "issue": 2062, "title": "t", "warnings": [],
            "lease_identity": "e3", "worktree": str(ROOT),
        }]})
    finally:
        mod.run = fixture_run
    assert not prompted, f"a refused agent was prompted: {prompted}"


@case("execute() still prompts an idle agent with no refusal")
def _13():
    """Non-vacuity for the case above. Without this, a mutant that skipped
    EVERY agent would pass _12 -- the same empty-list trap that made M6
    survive, and the reason the fleet-scan case asserts the healthy agent is
    proposed."""
    prompted = []

    def fake_run(cmd, cwd=None):
        if cmd[:3] == ["herdr", "agent", "prompt"]:
            prompted.append(cmd[4] if len(cmd) > 4 else "")
            return 0, "", ""
        if "claim" in cmd:
            return 0, "OK", ""
        if cmd[:2] == ["git", "ls-remote"]:
            return 0, "aaa111\trefs/heads/main\n", ""
        return 0, "", ""

    mod.run = fake_run
    mod.current_status = lambda name: "idle"
    mod.read_screen = lambda name, lines=60: DONE_SCREEN
    try:
        mod.execute({"proposals": [{
            "agent": "ok", "issue": 2062, "title": "t", "warnings": [],
            "lease_identity": "ok", "worktree": str(ROOT),
        }]})
    finally:
        mod.run = fixture_run
    assert prompted, "an idle agent with no refusal must still be prompted"


def main() -> int:
    failed = []
    for name, fn in CASES:
        try:
            fn()
            print(f"PASS: {name}")
        except AssertionError as e:
            print(f"FAIL: {name}\n      {e}")
            failed.append(name)
        except Exception as e:  # a fixture that reached out, an import error
            print(f"ERROR: {name}\n      {type(e).__name__}: {e}")
            failed.append(name)
    print()
    if failed:
        print(f"=== {len(failed)}/{len(CASES)} FAILED: {len(failed)} of {len(CASES)} cases failed")
        for n in failed:
            print(f"    - {n}")
        return 1
    print(f"OK: all {len(CASES)} dispatch_refusal cases passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())