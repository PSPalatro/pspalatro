#!/usr/bin/env python3
"""Control for the dispatcher's settle check (#2002).

The settle check exists because of what happened on 2026-10-01: two agents
finished verified, correct work and left it where one `git gc` from gone.
Three #1495 commits in a nested worktree with no remote; nine uncommitted
files of #1479 sequence capture in a pool worktree. Neither had a PR. The
dispatcher had reported success in both cases, because it treated "the turn
ended" as "the work landed".

So the guard must distinguish three states, not two:

    REACHABLE   a remote ref appeared since dispatch -- the work landed
    UNSETTLED   the agent is settled and NOTHING is on the remote
    UNKNOWN     the agent's status cannot be read -- never read as delivered

A guard that returns False (settled, fine) for UNKNOWN is the same failure
in the opposite direction: it manufactures a false all-clear, which is how
#1966's lease was orphaned. Both directions have to be tested.

Usage:  python3 tests/unit/dispatch_settle_control.py
Exit 0 when every case behaves; non-zero with the failing cases named.
"""

import importlib.util
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
DISPATCH = ROOT / "scripts" / "dispatch.py"

# The two ref-sets the fixture uses. ANY difference means the work landed.
#
# These are TOKENS, not lines, because that is what the code compares:
# `set(out.split())` splits a "sha\trefs/heads/x" line into two. Building the
# fixtures as whole lines and comparing them to tokens is a mismatch that
# reports REACHABLE forever -- the bug this control exists to catch.
BEFORE = {
    "aaa111", "refs/heads/main",
    "bbb222", "refs/heads/claims/issue-1500",
}
AFTER = BEFORE | {"ccc333", "refs/heads/fix/1500-the-work"}


def load():
    """Import dispatch.py without executing its main()."""
    spec = importlib.util.spec_from_file_location("dispatch_mod", DISPATCH)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load {DISPATCH}")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


class Fixture:
    """Stand in for the module's two outside calls.

    `unsettled()` decides by asking git what the remote holds and herdr what
    the agent is doing. Both are stubbed so each case states its own world
    instead of depending on a live fleet.
    """

    def __init__(self, mod, refs, status, ls_rc=0, screen="no refusal on this screen"):
        self.mod = mod
        self.refs = refs
        self.status = status
        self.ls_rc = ls_rc
        # #2093: unsettled() now also reads the agent's screen, to tell a
        # REFUSED turn from a finished one. This fixture's job is to prove that
        # addition did not change any of the #2002 verdicts, so it states a
        # screen with no refusal on it and the push advice must survive intact.
        # A screen WITH a refusal is tested in dispatch_refusal_control.py.
        self.screen = screen
        self.calls = []

    def run(self, cmd, cwd=None):
        self.calls.append(cmd)
        if cmd[:2] == ["git", "ls-remote"]:
            if self.ls_rc != 0:
                return self.ls_rc, "", "git: network unreachable"
            # The remote holds `self.refs` NOW. The `before` snapshot the
            # caller passes is a separate argument to unsettled(); the stub
            # must not echo it back, or every case compares a set to itself
            # and REACHABLE comes out true forever.
            return 0, "".join(f"{r}\n" for r in sorted(self.refs)), ""
        raise AssertionError(f"unexpected command in the settle check: {cmd}")

    def current_status(self, name):
        return self.status

    def read_screen(self, name, lines=60):
        return self.screen


def verdict(fx, before, issue=1500, snapshot_ok=True):
    """Run the real unsettled() against a stubbed world.

    `before` is the dispatch-time ref snapshot. `snapshot_ok=False` states that
    the snapshot itself could not be taken, which is what dispatch.py turns into
    an empty set -- a value the settle pass cannot distinguish from a genuinely
    empty remote. It is passed through separately so the case does not have to
    lie about the remote's contents.

    unsettled() takes the snapshot as `before | None`: None means "the snapshot
    failed", which is distinct from set() meaning "the remote was empty".
    """
    fx.mod.run = fx.run
    fx.mod.current_status = fx.current_status
    fx.mod.read_screen = fx.read_screen
    return fx.mod.unsettled("a", str(ROOT), issue,
                           before if snapshot_ok else None)


CASES = []


def case(name, expect_bad, expect_frag):
    def deco(fn):
        CASES.append((name, expect_bad, expect_frag, fn))
        return fn
    return deco


mod = load()

# ---------------------------------------------------------------- the arms

@case("a settled agent with nothing on the remote is UNSETTLED", True,
      "NOTHING")
def _1():
    fx = Fixture(mod, set(BEFORE), "done")
    bad, why = verdict(fx, set(BEFORE))
    assert bad is True, f"expected UNSETTLED, got reachable: {why}"
    assert "NOTHING" in why, why
    assert "1500" in why, why


@case("a new remote ref since dispatch is REACHABLE", False, "reachable")
def _2():
    fx = Fixture(mod, set(AFTER), "done")
    bad, why = verdict(fx, set(BEFORE))
    assert bad is False, f"expected REACHABLE, got UNSETTLED: {why}"
    assert "reachable" in why, why


@case("an agent still working is not called UNSETTLED", True, "in flight")
def _3():
    fx = Fixture(mod, set(BEFORE), "working")
    bad, why = verdict(fx, set(BEFORE))
    assert bad is True, f"expected in-flight, got reachable: {why}"
    assert "in flight" in why, why


# ------------------------------------------------------- the fail-closed arm

@case("an unreadable agent status is UNSETTLED, never a false all-clear", True,
      "unreadable")
def _4():
    fx = Fixture(mod, set(BEFORE), None)
    bad, why = verdict(fx, set(BEFORE))
    assert bad is True, (
        "an unreadable status must not read as delivered -- that is the "
        f"direction that orphaned #1966, but got: {why}"
    )
    assert "unreadable" in why, why


@case("an unreadable remote is UNSETTLED, not assumed fine", True, "UNKNOWN")
def _5():
    fx = Fixture(mod, set(BEFORE), "done", ls_rc=128)
    bad, why = verdict(fx, set(BEFORE))
    assert bad is True, f"a failed ls-remote must not read as delivered: {why}"
    assert "UNKNOWN" in why, why


# --------------------------------------- a snapshot taken too late is blind

@case("snapshotting AFTER the work landed reports it as unchanged", True, None)
def _6():
    # If the dispatcher snapshotted refs after prompting, it would compare the
    # work to itself and call it reachable forever. This is the exact bug the
    # before/after split exists to prevent, so it is asserted, not assumed.
    fx = Fixture(mod, set(AFTER), "done")
    bad, _ = verdict(fx, set(AFTER))
    assert bad is True, (
        "comparing a post-prompt snapshot against itself reports REACHABLE "
        "with the work already present -- the guard would be blind"
    )


# ------------------------------------------- the snapshot itself failed (#2003)
#
# The control above covers an unreadable remote AT SETTLE TIME. This is the
# other end of the same wire, and it was unguarded:
#
#     rc0, out0, _ = run(["git", "ls-remote", "--heads", "github"], ...)
#     before = set(out0.split()) if rc0 == 0 else set()
#
# If that snapshot FAILS, `before` is the empty set -- indistinguishable from a
# remote that genuinely had no refs. The settle pass then compares the remote
# against nothing, so every ref the remote already held reads as "appeared since
# dispatch", and a settled agent with NOTHING pushed reports REACHABLE.
#
# That is #2003's exact failure -- a false all-clear on a turn that ended
# without delivering -- reached through a different door: the same guard that
# catches a failed settle-time read fails OPEN on a failed dispatch-time one.
# A network blip at dispatch silently disables the check for that agent.
#
# The empty set is a legitimate value only if it came from a real empty remote.
# The snapshot must therefore carry whether it SUCCEEDED, and an unsuccessful
# snapshot must be UNSETTLED, never "everything is new".


@case("a snapshot that FAILED at dispatch is UNSETTLED, not a false all-clear", True,
      "snapshot")
def _7():
    fx = Fixture(mod, set(BEFORE), "done")
    # The remote is readable and UNCHANGED; nothing was pushed. Only the
    # dispatch-time snapshot failed.
    bad, why = verdict(fx, None, snapshot_ok=False)
    assert bad is True, (
        "a failed dispatch-time snapshot makes `before` empty, so every ref the "
        "remote already held reads as newly appeared and a settled agent with "
        f"nothing pushed is reported REACHABLE -- but got: {why}"
    )
    assert "snapshot" in why, why



@case("the caller does not turn a FAILED snapshot into an empty set", True, "None")
def _8():
    """#2003 again, at the site it actually lived.

    _7 removes the guard in unsettled(); this covers the OTHER half, which is
    where the defect was written. The caller read:

        before = set(out0.split()) if rc0 == 0 else set()

    so a failed ls-remote stashed an empty set. Mutating that line back to
    `else set()` must fail a control -- otherwise the line is untested and the
    fix can be reverted silently. It did survive once, which is why this exists.

    So the fix is not "unsettled() ignores an empty before"; it is that the
    caller must not manufacture one. This asserts the caller's own expression:
    the failed branch must be None, not set().

    Matched with an anchored regex rather than a substring search, so a comment
    or docstring quoting the old form cannot satisfy this.
    """
    src = DISPATCH.read_text()
    m = re.search(
        r"^\s*before\s*=\s*set\(out0\.split\(\)\)\s*if\s*rc0\s*==\s*0\s*else\s*(\S+)",
        src, re.M)
    assert m, "could not find the snapshot line in dispatch.py"
    assert m.group(1) == "None", (
        "a failed dispatch-time snapshot must be recorded as None, not as an "
        "empty set -- an empty set is a real reading of an empty remote, and "
        "against one holding main and every claim ref it makes all of them look "
        f"newly appeared. Found: before = ... else {m.group(1)}"
    )


def main() -> int:
    passed = failed = 0
    for name, _, _, fn in CASES:
        try:
            fn()
        except AssertionError as e:
            failed += 1
            print(f"  FAIL: {name}\n         {e}")
        except Exception as e:  # noqa: BLE001 - a control that errors is a failure
            failed += 1
            print(f"  FAIL: {name}\n         {type(e).__name__}: {e}")
        else:
            passed += 1
            print(f"  ok:   {name}")
    print(f"\n=== {len(CASES)} cases: {passed} passed, {failed} failed ===")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
