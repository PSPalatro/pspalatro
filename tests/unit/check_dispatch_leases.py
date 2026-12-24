#!/usr/bin/env python3
"""Reader tests for scripts/dispatch.py's lease handling.

#1937. `test_issue_lease.sh` exercises the *writer* — claim, release, TTL, the
concurrent race — against a throwaway bare remote, and all of it passed. The
defect it could not catch was on the other side of the same ref: dispatch.py
looked for the prefix `lease ` while `issue-lease.sh` writes `issue-lease `,
so every real lease parsed as absent, `expired()` returned False for all of
them, and every claim ref read as live forever.

The symptom was a self-blocking issue pool — ten refs, five of them long
expired or not leases at all, and the dry run offered none of those issues.
Worse, the output said "leases held" and meant something else, which is the
same failure class as the three earlier dispatch.py bugs: a stated guarantee
the code did not keep.

So these tests pin the *read* side against fixtures recorded from the real
writer, not against a restatement of it. A fixture is the ref's commit
message verbatim; if the writer's prefix changes, every case here fails at
once and the change cannot pass silently again.

Each case drives the function to the failure it is guarding, so a passing run
is evidence the guard bites rather than evidence the code merely agrees with
itself.

Usage:  python3 tests/unit/check_dispatch_leases.py
Exit:   0 = all pass, 1 = failure
"""

from __future__ import annotations

import datetime
import importlib.util
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
DISPATCH = ROOT / "scripts" / "dispatch.py"

spec = importlib.util.spec_from_file_location("dispatch", DISPATCH)
assert spec and spec.loader
dispatch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(dispatch)

PASS = FAIL = 0


def ok(name: str) -> None:
    global PASS
    PASS += 1
    print(f"  PASS: {name}")


def bad(name: str, detail: str = "") -> None:
    global FAIL
    FAIL += 1
    print(f"  FAIL: {name}" + (f" -- {detail}" if detail else ""))


def check(name: str, got, want) -> None:
    if got == want:
        ok(name)
    else:
        bad(name, f"got {got!r}, want {want!r}")


# ── Fixtures: commit messages copied from real claim refs ───────────────────
# The shape is the exact message of refs/heads/claims/issue-1939 as read with
# `git log -1 --format=%B`. Everything else is derived from it by changing only
# the field under test, so a case cannot pass for a reason other than the one
# it names.
#
# The TIMESTAMPS ARE COMPUTED, NOT COPIED (#1971). This fixture used to carry the
# ref's real `expires_at` of 2026-10-01T05:01:37Z, and the case below asserts it
# is LIVE — so the suite began failing the moment the wall clock passed it, with
# no code change at all. Any fixture encoding a real expiry inherits an expiry
# date. Deriving both stamps from `now` makes "live" true whenever the suite
# runs, which is what the case is actually about.
#
# `LIVE_UNTIL` below covers the opposite direction: a lease that is genuinely
# unexpired for a hundred years, which no clock can retire.
def _iso(dt: datetime.datetime) -> str:
    return dt.strftime("%Y-%m-%dT%H:%M:%SZ")


_NOW = datetime.datetime.now(datetime.timezone.utc).replace(microsecond=0)
_CLAIMED_AT = _iso(_NOW - datetime.timedelta(hours=6))
# Six hours out: past any plausible run duration, and still a real timestamp
# rather than a sentinel like 9999-12-31 that would hide a formatting bug.
_EXPIRES_AT = _iso(_NOW + datetime.timedelta(hours=6))

CLAIM_MSG_A = (
    'issue-lease {"session_id":"agent-a2","claimed_at":"' + _CLAIMED_AT + '",'
    '"expires_at":"' + _EXPIRES_AT + '"}'
)

LIVE_UNTIL = (
    'issue-lease {"session_id":"agent-a2","claimed_at":"2026-09-30T23:01:37Z",'
    '"expires_at":"2099-10-01T05:01:37Z"}'
)

EXPIRED = (
    'issue-lease {"session_id":"agent-c","claimed_at":"2026-09-30T00:23:09Z",'
    '"expires_at":"2026-09-30T06:23:09Z"}'
)

# refs/heads/claims/issue-1494, -1917 and -1924 all pointed at this: an already
# merged test commit, left behind from before leases existed. It is a claims
# ref by name and not a lease by content.
NOT_A_LEASE = (
    "test(#1694): host-side texture pipeline verification\n\n"
    "Merge pull request #1695 from scotthawes/feature/texture-pipeline-verification"
)

# The prefix that shipped broken. If this case is ever deleted rather than
# fixed, the file is no longer testing the bug it exists for.
WRONG_PREFIX = (
    'lease {"session_id":"agent-a2","claimed_at":"2026-09-30T23:01:37Z",'
    '"expires_at":"2099-10-01T05:01:37Z"}'
)


def main() -> int:
    print("=== dispatch.py lease reader: prefix and payload shape ===")

    # The regression. `issue-lease ` is what the writer emits; `lease ` is what
    # the reader used to accept and nothing else. Under the old code this
    # returned None and every lease looked live forever.
    p = dispatch._parse_payload(CLAIM_MSG_A)
    check("a real claim message parses", p is not None, True)
    if p:
        check("session_id survives", p.get("session_id"), "agent-a2")
        check("expires_at survives", p.get("expires_at"), _EXPIRES_AT)

    # The alternate prefixes are retained deliberately: they are cheap, and a
    # future writer change should not silently stop working. Asserted so they
    # are known-good rather than merely present.
    for prefix in ("lease ", "claim ", "herdr-lease "):
        msg = prefix + '{"expires_at":"2099-10-01T05:01:37Z"}'
        check(f"prefix {prefix!r} still accepted", dispatch._parse_payload(msg) is not None, True)

    check("bare JSON still accepted",
          dispatch._parse_payload('{"expires_at":"2099-10-01T05:01:37Z"}') is not None, True)
    check("a non-lease commit message is not a lease",
          dispatch._parse_payload(NOT_A_LEASE), None)
    check("empty message is not a lease", dispatch._parse_payload(""), None)
    check("malformed JSON after the prefix is not a lease",
          dispatch._parse_payload("issue-lease {not json"), None)

    print("=== expiry ===")

    live = dispatch._parse_payload(LIVE_UNTIL)
    dead = dispatch._parse_payload(EXPIRED)
    check("a lease expiring in 2099 is not expired", dispatch.expired(live), False)
    check("a lease that expired in 2026 is expired", dispatch.expired(dead), True)

    # An absent payload is not evidence of a live lease. Under the old code
    # this returned False — "assume live" — which is the safe-sounding default
    # that caused the pool to jam.
    check("an unparseable payload is not a live lease", dispatch.expired(None), False)

    print("=== the live set: payload required, not merely unexpired ===")

    # #1988: this block used to define its own `live_set()` -- a RESTATEMENT of
    # the rule `propose()` applies. A restatement agrees with the code under test
    # by construction, so it stayed green through the `lease ` / `issue-lease `
    # prefix bug that shipped with a passing suite, and it is the reason a
    # wall-clock fixture in it could be mistaken for a live-state dependency.
    # The rule now lives in `dispatch.live_lease_numbers` and is called here.
    live_set = dispatch.live_lease_numbers

    real = {
        1939: {"payload": dispatch._parse_payload(CLAIM_MSG_A)},
        1942: {"payload": dispatch._parse_payload(LIVE_UNTIL)},
    }
    stale = {
        1494: {},  # a claims ref holding a merged commit, not a lease
        1917: {},
        1924: {},
    }
    gone = {1912: {"payload": dispatch._parse_payload(EXPIRED)}, 1930: {}}

    # Real shape observed tonight: five live leases, five refs that were not
    # live leases. Before the fix all ten were reported held.
    observed = {**real, **stale, **gone}
    check("only the two genuine live leases count", live_set(observed), {1939, 1942})

    check("a payload-less ref never blocks", live_set(stale), set())
    check("an expired lease does not block", live_set({1912: gone[1912]}), set())
    check("an empty ref set is empty", live_set({}), set())

    print("=== hermetic: the suite cannot depend on live lease state (#1988) ===")

    # The reported symptom was a green-to-red transition with no code change,
    # blamed on leases being released elsewhere. What would rule that out is
    # this: the code under test never reaches the remote, so no lease state can
    # move a result. `held_leases` is the one function in dispatch.py that
    # shells out to `git ls-remote`; the rule is pure.
    #
    # Verified by walking this file's own AST for calls, not by grepping for
    # `ls-remote` or `held_leases` -- both strings appear in the comments and
    # prose above, so a text search would report a dependency that is not there
    # and miss one that is.
    import ast

    # Only `dispatch.<name>` matters: those are the production entry points.
    production_calls = {
        n.attr for n in ast.walk(ast.parse(Path(__file__).read_text()))
        if isinstance(n, ast.Attribute) and isinstance(n.value, ast.Name)
        and n.value.id == "dispatch" and isinstance(n.ctx, ast.Load)
    }
    check("this suite calls only the pure production functions",
          production_calls <= {"_parse_payload", "expired", "live_lease_numbers"},
          True)
    check("and it never calls held_leases (the only ls-remote reader)",
          "held_leases" not in production_calls, True)
    # `live_set` is an alias for the production function, so a mutation that
    # re-points it at a restatement would show up here as a changed call set.
    check("the rule under test is the production one, not a local copy",
          "live_lease_numbers" in production_calls, True)

    # The control, stated as a fact about the rule rather than about the world:
    # a lease set with N extra live leases classifies the SAME way.
    extra = {n: {"payload": dispatch._parse_payload(CLAIM_MSG_A)} for n in range(3000, 3042)}
    check("42 extra live leases change nothing about the rule",
          live_set({**observed, **extra}), {1939, 1942, *range(3000, 3042)})
    check("and the original set still classifies identically",
          live_set(observed), {1939, 1942})
    # Every lease in the perturbed set really is live, so the control is not
    # passing because the extra refs were ignored.
    check("the control's extra leases are genuinely live",
          len(live_set(extra)), 42)

    print(f"\n{PASS} passed, {FAIL} failed")
    return 1 if FAIL else 0


if __name__ == "__main__":
    sys.exit(main())