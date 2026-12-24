#!/usr/bin/env python3
"""Propose agent dispatches for a multi-agent herdr fleet.

Deterministic scheduling aid, not a coordinator. It answers one question:
"given the agents that are idle and the issues that are unclaimed, which
pairs can safely run at the same time?" It does not rank issues by merit
and it does not hold a goal across a long piece of work.

Safety rules it enforces, because these are the ones a human reading five
panes will miss:

  * never propose an issue that already has a live lease -- unless re-pairing
    it to the same live agent identity that holds it, which renews instead of
    claiming (#2373). A proposal that races the atomic Git-ref CAS wastes a
    dispatch;
  * never propose a second agent into a directory another running agent has
    already claimed -- leases stop two agents taking the SAME issue, not two
    agents converging on the same source tree. Measured cross-agent conflict
    rate is ~41.7%, and it is semantic, so git will not catch it. A worktree
    with a live session refuses a second agent; an errored/dead one does not
    (#2491, shared with the manual wrapper scripts/prompt_agent.sh);
  * never propose a dispatch to an agent that is not idle.

What stays human: which issue matters, and reviewing what comes back.

Usage:
    scripts/dispatch.py                 # propose pairs, print the commands
    scripts/dispatch.py --json          # machine-readable, for an agent to read
    scripts/dispatch.py --include 1930  # seed a specific issue
    scripts/dispatch.py --dirs src/ui src/screen      # widen the conflict check

Exit codes:
    0   dry-run: proposals printed (possibly zero); --execute: at least one
        pair was dispatched
    1   dry-run: no idle agents, or no unclaimed issues; --execute: zero pairs
        dispatched (nothing ran -- see the "dispatched NOTHING" message)
    2   prereq missing (herdr / gh not on PATH, not a git repo)

#2157: the exit code and the final message must agree. `--execute` used to
print `done` unconditionally and exit 1 when it had dispatched nothing -- a
success word over a no-op. Now `done` is printed only when at least one pair
ran, and the exit code is 0 exactly then.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys

# #2003: the fleet spans two checkouts of the same remote, so every git
# question about an agent's worktree must be asked of the repo that owns it.
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import dispatch_guard as dg  # noqa: E402  (#2491)
import dispatch_worktree as dt  # noqa: E402
from dispatch_issue_dirs import issue_dirs  # noqa: E402  (#2158)

BRANCH_REF = dt.BRANCH_REF

# Directories that mean "two agents here are probably fighting". The lease
# already covers same-issue collisions; this covers the different-issue,
# same-source-tree case that git cannot see.
DEFAULT_CONFLICT_DIRS = ["src", "tests/unit"]

# Labels that make an issue a poor unattended dispatch: it needs a human
# decision, a design call, or hardware we do not have.
SKIP_LABELS = {"design", "hardware", "tracking"}

# Labels for work no agent can finish, whatever its cleverness. These are the
# failures that live outside the repository: a billing problem needs a credit
# card, not a patch. Dispatching one produces an agent that opens a PR
# documenting that it cannot proceed. #1532 is the live example -- GitHub
# Actions refused account-wide for a failed payment.
# The integration line. Read from the remote by URL rather than by local ref
# name: a checkout that never fetched it answers about a different tree, and a
# MISSING ref is not a DIVERGED one (#1559). Overridable so a control can point
# it at its own fixture instead of a live remote.
INTEGRATION_REF = os.environ.get(
    "DISPATCH_INTEGRATION_REF", "refs/remotes/github/main"
)

# The artefact each already-landed issue names, as SYMBOLS to look for on the
# integration ref (#2092). A path or a sha would not do: the point is to match the
# work even when it landed keyed to a sibling issue number. An issue absent here
# is dispatchable -- absence of evidence is not evidence of landing.
#
# #2147 is here because it was proposed to an agent three times in one day while
# its fix sat on main the whole time. The fix is NOT "re-record the goldens" --
# the pixels were correct and the `game_build` label was stale, so the landed
# change re-anchored the five fixtures' label to the commit that actually drew
# them. `8821d8e3` is that anchor, and it now appears in
# tests/integration/golden/golden.json on main, which is the fix's own output
# rather than a restatement of the issue.
LANDED_SYMBOLS: dict[int, list[str]] = {
    2147: ["8821d8e3"],
    # #2139 shipped in PR #2165 and was proposed to d3 within the hour, for the
    # same reason as #2147: the change record landed, the symbol entry did not.
    # `build/.sfo-stamp` is the stamp file the fix introduced to decide when
    # PARAM.SFO must be rebuilt, and the check script that asserts it. Neither
    # string could exist without that fix.
    2139: ["build/.sfo-stamp"],
    # #2138 shipped in PR #2169 and was proposed to e3 the same evening. Third
    # instance of the identical defect. `JP2138_TARGET` is the unit-test target
    # the fix added for tests/unit/test_joker_parity_2138.c, so it cannot predate
    # the fix. Note the helpers it routes through (game_util_is_card_suit and
    # friends) were NOT usable here: they predate the fix in events_score.c.
    2138: ["JP2138_TARGET"],
}

NEEDS_HUMAN_LABELS = {"billing", "account", "ci-billing"}

# Body phrases that mark the same class of work. Deliberately blunt: a
# mis-classified issue costs one refused dispatch, and a wrongly dispatched
# one costs an agent a full turn and a lease.
NEEDS_HUMAN_PHRASES = (
    "spending limit",
    "payment",
    "billing",
    "account-wide",
    "invoic",
)


def run(cmd: list[str], cwd: str | None = None) -> tuple[int, str, str]:
    try:
        p = subprocess.run(cmd, capture_output=True, text=True, cwd=cwd, timeout=90)
        return p.returncode, p.stdout, p.stderr
    except (OSError, subprocess.SubprocessError) as exc:
        return 127, "", str(exc)


def repo_root() -> str:
    rc, out, _ = run(["git", "rev-parse", "--show-toplevel"])
    if rc != 0:
        return ""
    return out.strip()


def have(binary: str) -> bool:
    rc, _, _ = run(["which", binary])
    return rc == 0


# --------------------------------------------------------------------------
# fleet


# #2112: "is this worktree nested inside another one" was a substring test on
# the path shape the fleet used to have:
#
#     is_nested = "/.worktrees/" in cwd
#
# which was wrong in BOTH directions at once:
#
#   * it never fired for this fleet -- agent worktrees live under
#     `.herdr/worktrees/…`, which contains no `/.worktrees/`, so every current
#     agent read as safe and the check was inert;
#   * it fired on a legitimate location -- a normal worktree created at the
#     shared `.worktrees/wt-a` path documented in GIT_WORKFLOW.md:156 read
#     `nested=True` and was hard-skipped as a hazard, the inverse of intent;
#   * it matched any single `/.worktrees/`, where the documented chain signature
#     (GIT_WORKFLOW.md:163) is two levels.
#
# So the shape is asked of git instead of guessed from a string. `git worktree
# list --porcelain` reports every worktree's real path, so a cwd that is not in
# that list but sits UNDER one of those paths is nested -- true for either the
# two-level `.worktrees/x/.worktrees/y` chain or a `.herdr` pool, and still
# correct if the fleet moves its worktrees again.
#
# Fails OPEN: an unreadable worktree list yields an empty set, so nothing is
# called nested. That is the right direction here -- a false "safe" sends an
# operator to look, whereas a false "hazard" blocks real capacity with no
# evidence. #2112's own framing is the general case: a check that never runs
# reads as a check that passed.
_worktree_paths: set[str] | None = None
_primary_worktree: str | None = None


def worktree_paths() -> set[str]:
    """Absolute paths of every worktree git knows about, or empty if unreadable."""
    global _worktree_paths, _primary_worktree
    if _worktree_paths is None:
        rc, out, _ = run(["git", "worktree", "list", "--porcelain"])
        paths: set[str] = set()
        first: str | None = None
        if rc == 0:
            for line in out.splitlines():
                if line.startswith("worktree "):
                    p = os.path.realpath(line[len("worktree "):].strip())
                    if p:
                        # git lists the PRIMARY checkout first, always.
                        if first is None:
                            first = p
                        paths.add(p)
        _worktree_paths = paths
        _primary_worktree = first
    return _worktree_paths


def primary_worktree() -> str | None:
    """The primary checkout's path, or None if the list was unreadable."""
    worktree_paths()  # populates the cache
    return _primary_worktree


def is_nested_cwd(cwd: str) -> bool:
    """True when `cwd`'s worktree is itself inside ANOTHER worktree.

    The containing worktree is found by longest-prefix match against the paths
    git reports, and the question asked of it is whether IT sits under a
    worktree that is not the primary checkout. Plain containment gets every case
    wrong, in both directions:

      * `repo/.worktrees/wt-a` is under `repo` -- but `repo` IS the primary, and
        `wt-a` is a normal worktree at the shared location
        GIT_WORKFLOW.md:156 documents, not a hazard. This is the false positive
        #2112 reports;
      * `repo/.worktrees/wt-a/src` is under `wt-a`, but it is an ordinary
        subdirectory of an agent's own worktree; calling it nested would
        hard-skip real capacity;
      * `.../wt-a/.worktrees/y` is the documented chain (GIT_WORKFLOW.md:163):
        `y`'s own worktree sits inside `wt-a`, which is not the primary -- so it
        IS a hazard, and the #2000 guard must still hold.

    So: find the worktree that OWNS cwd, then ask whether that worktree sits
    inside another one that is not the primary. Realpath throughout, because
    `/tmp` -> `/private/tmp` on macOS would otherwise never match the path git
    prints.
    """
    if not cwd:
        return False
    try:
        real = os.path.realpath(os.path.expanduser(cwd))
    except OSError:
        return False
    paths = worktree_paths()
    primary = primary_worktree()
    if not paths:
        return False
    norm = {p: p.rstrip(os.sep) + os.sep for p in paths}

    # Longest matching prefix wins: the most specific worktree owning this cwd.
    owner = None
    for p in paths:
        if real == p or real.startswith(norm[p]):
            if owner is None or len(p) > len(owner):
                owner = p
    # Not inside any worktree this repo knows, or it IS the primary checkout:
    # not this hazard.
    if owner is None or owner == primary:
        return False

    # Nested means the owning worktree sits inside ANOTHER worktree that is not
    # the primary. The primary is excluded from the ancestor count, and that
    # exclusion is the whole of the #2112 false positive: every ordinary
    # worktree at `<repo>/.worktrees/wt-a` has the primary as an ancestor, so
    # counting it would make every worktree in the repo look nested.
    #
    # Depth is deliberately not thresholded at two. Counting ancestors (rather
    # than looking for a `/.worktrees/.*/.worktrees/` shape) is what makes this
    # work for a `.herdr` pool, whose depth and naming have nothing to do with
    # the `.worktrees` chain signature, and still correct if the fleet moves its
    # worktrees again.
    onorm = owner.rstrip(os.sep) + os.sep
    return any(o != owner and o != primary and onorm.startswith(norm[o])
               for o in paths)


def agents() -> list[dict]:
    """Live herdr agents, keyed by name. Empty list if herdr is unusable."""
    rc, out, err = run(["herdr", "agent", "list"])
    if rc != 0:
        print(f"dispatch: herdr agent list failed: {err.strip()}", file=sys.stderr)
        return []
    try:
        rows = json.loads(out).get("result", {}).get("agents", [])
    except json.JSONDecodeError:
        print("dispatch: could not parse herdr agent list", file=sys.stderr)
        return []

    fleet = []
    for a in rows:
        name = a.get("name")
        if not name:  # unnamed agent: not addressable, cannot be prompted
            continue
        cwd = a.get("foreground_cwd") or a.get("cwd") or ""
        # #2000: a nested path is a hazard wherever it lives, but WHY it is
        # skipped is two different facts and the operator needs the right one.
        #
        #   nested + path exists  -> live nested worktree: re-home it
        #   nested + path missing -> the recorded cwd is GONE. Nothing in the
        #                             tree can make this agent dispatchable
        #                             again; re-homing means restarting the
        #                             pane, which is the operator's call.
        #
        # Design note: the existence test is deliberately NOT what makes them
        # different. Testing existence would classify a just-removed nested
        # tree as "safe" for as long as the directory lingers -- reintroducing
        # the exact race this guard exists to close. The distinction is
        # informational: BOTH states hard-skip, for the same reason, always.
        is_nested = is_nested_cwd(cwd)
        cwd_exists = bool(cwd) and os.path.isdir(os.path.expanduser(cwd))
        fleet.append(
            {
                "name": name,
                "pane_id": a.get("pane_id", ""),
                "status": a.get("agent_status", "unknown"),
                "cwd": cwd,
                # A path inside another worktree is the signature of the
                # nested-worktree chain; it is a hazard, not a location.
                "nested": is_nested,
                # Recorded cwd no longer exists. Kept separate from `nested` so
                # the skip can SAY which, since the remedy differs: a live
                # nested tree is fixed by re-homing the agent, a missing one
                # only by restarting its pane.
                "cwd_missing": is_nested and not cwd_exists,
            }
        )
    return fleet


# ---- #2093: a REFUSED turn is neither finished nor in flight --------------
#
# Measured, not assumed, before writing this (the issue asked for that):
#
#   herdr agent list, 13 live agents -> agent_status is EXACTLY
#   {done, idle, working}. There is no blocked/error state and no second key
#   carrying one. So half 1 of the issue ("a distinct status, if herdr can
#   supply one") is NOT available, and half 2 is the only option.
#
# The signature must not be the error text. Measured on the live fleet: an
# agent that is merely TALKING ABOUT a refusal has every candidate string on
# its screen, because this very detector's own output quoted them. Trimming
# the tail does not help -- the pane keeps the whole scrollback in every
# `herdr agent read` source mode (visible/recent/recent-unwrapped/detection),
# at 12 lines and at 120. So matching on "Provider has been unresponsive"
# would flag the very agent doing the triage.
#
# What is used instead is the harness's OWN transcript marker, a fixed
# literal in agent/turn_failure_copy.py:
#
#   FAILED_TURN_NOTICE            "Your request was not processed. Send it
#                                   again if you still want me to carry it out."
#   PARTIAL_FAILED_TURN_NOTICE    "This turn did not complete. Some actions may
#                                   already have run; verify their effects
#                                   before resending."
#
# The module docstring there is explicit that these are Hermes-authored and
# that "no provider/model error or refusal detail is ever interpolated", which
# is exactly the property wanted: the provider's own words are excluded, so a
# refusal quoted inside a turn cannot produce this line, and an agent writing
# about the failure cannot either. Both are announcements ABOUT a turn, not
# text FROM the provider.
#
# Scope, stated plainly: this DETECTS AND REPORTS. It cannot fix a rate limit.
# The value is that the operator learns "e3 cannot run, stop prompting it"
# instead of "e3 is idle, prompt it again".
REFUSED_MARKERS = (
    "Your request was not processed.",
    "This turn did not complete.",
)


def refusal_from_screen(screen: str) -> str | None:
    """The refusal notice found in `screen`, or None. Pure: no I/O.

    Returns the matched notice so the operator sees the harness's own wording
    rather than a reconstruction of it.
    """
    if not screen:
        return None
    for marker in REFUSED_MARKERS:
        if marker in screen:
            return marker
    return None


def read_screen(name: str, lines: int = 60) -> str | None:
    """One agent's screen text, or None if it cannot be read.

    None means UNKNOWN, and is deliberately not "" -- an unreadable screen
    must not read as "no refusal here". That is the same direction that
    manufactures a false all-clear, which is how #1966's lease was orphaned.

    A FAILING read is UNKNOWN, not an error, and that includes `run` raising.
    Several controls stub `run` to answer git and raise on anything else -- that
    is how they stay hermetic, and it is a guard worth keeping. An unguarded
    `herdr agent read` made dispatch_already_landed_control.py (and the refusal
    control's own propose() cases) fail on a stub, which is not evidence about
    the code under test. Detection is best-effort by nature: a screen we cannot
    read is a screen we know nothing about, and the caller already has a defined
    behaviour for that -- report it and carry on. Letting the exception escape
    would turn "cannot detect" into "the dispatcher crashed", which is strictly
    worse than the silent miss this issue is fixing.
    """
    try:
        rc, out, _ = run(["herdr", "agent", "read", name, "--lines", str(lines)])
    except Exception:
        return None
    if rc != 0 or not out:
        return None
    return out


def current_status(name: str) -> str | None:
    """Re-read one agent's live status, or None if it cannot be determined.

    `report()` snapshots the whole fleet once, before any prompt is sent, so a
    status read there is stale by the time `execute()` acts on it. Returns None
    rather than guessing: an unreadable status must not be treated as `idle`,
    which is the direction that produces the orphan this guards against.
    """
    rc, out, _ = run(["herdr", "agent", "list"])
    if rc != 0:
        return None
    try:
        rows = json.loads(out).get("result", {}).get("agents", [])
    except (ValueError, AttributeError):
        return None
    for a in rows:
        if a.get("name") == name:
            return a.get("agent_status")
    return None


# --------------------------------------------------------------------------
# leases


def held_leases(root: str, remote: str = "github") -> dict[int, dict]:
    """Issues with a live lease on the remote, read from the claim refs."""
    rc, out, _ = run(
        ["git", "ls-remote", "--heads", remote, "refs/heads/claims/issue-*"], cwd=root
    )
    if rc != 0:
        print(f"dispatch: ls-remote {remote} failed; treating all issues as free", file=sys.stderr)
        return {}
    held: dict[int, dict] = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) != 2:
            continue
        sha, ref = parts
        m = re.search(r"issue-(\d+)$", ref)
        if not m:
            continue
        # The lease JSON is the commit BODY. `%s` is the subject line, so
        # reading it here made every payload parse as absent -- which made
        # `expired()` return False for every lease, i.e. every claim ref was
        # treated as live forever. That is what made the open-issue pool look
        # permanently exhausted: five refs were long expired, plus three that
        # pointed at merged commits rather than leases, and none of them
        # released an issue.
        rc2, log, _ = run(["git", "log", "-1", "--format=%B", sha], cwd=root)
        payload = _parse_payload(log.strip()) if rc2 == 0 else None
        held[int(m.group(1))] = {"sha": sha, **({"payload": payload} if payload else {})}
    return held


def _parse_payload(subject: str) -> dict | None:
    """Lease payloads ride in the claim commit message as JSON after a prefix.

    The prefix that `issue-lease.sh` actually writes is `issue-lease `. This
    list omitted it, so `_parse_payload` returned None for every real lease --
    `expired()` then returned False for all of them and every claim ref read as
    live forever. Nothing was ever recognised as a lease, so nothing was ever
    released: the open-issue pool looked permanently exhausted while five refs
    were long expired and three more pointed at merged commits rather than
    leases at all. `scripts/issue-lease.sh status <n>` reads the same payload
    correctly and reported all of them unclaimed, which is what exposed it.
    """
    for prefix in ("issue-lease ", "lease ", "claim ", "herdr-lease "):
        if subject.startswith(prefix):
            try:
                return json.loads(subject[len(prefix) :])
            except json.JSONDecodeError:
                return None
    if subject.startswith("{"):
        try:
            return json.loads(subject)
        except json.JSONDecodeError:
            return None
    return None


def live_lease_numbers(leases: dict[int, dict]) -> set[int]:
    """The issues `held_leases` reports that actually block dispatch.

    Extracted from `propose` (#1988) so the rule lives in one place. It used to
    be written out inline there AND restated a second time in
    `check_dispatch_leases.py` as a local `live_set()` -- and a test that
    restates the code under test agrees with it by construction: the copy went
    green the moment production's prefix changed, which is how the `lease ` /
    `issue-lease ` bug shipped with a passing suite. The test now calls this.

    A ref blocks only when it carries a payload AND that payload is unexpired.
    Both halves matter: a claims ref holding a merged commit is a claims ref by
    name and not a lease by content, and `expired(None)` is False, so treating
    "no payload" as live is what made stale refs look held forever.
    """
    return {
        n
        for n, d in leases.items()
        if d.get("payload") and not expired(d["payload"])
    }


def expired(payload: dict | None) -> bool:
    """A lease is live until its ttl_ms elapses. Unknown means assume live."""
    if not payload:
        return False
    expires = payload.get("expires") or payload.get("expires_at")
    if not expires:
        return False
    import datetime as _dt

    try:
        ts = _dt.datetime.strptime(str(expires), "%Y-%m-%dT%H:%M:%SZ").replace(
            tzinfo=_dt.timezone.utc
        )
    except ValueError:
        return False
    return ts <= _dt.datetime.now(_dt.timezone.utc)


def lease_op(issue: int, identity: str, leases: dict[int, dict]) -> str:
    """The lease verb for one pair: "renew" or "claim".

    #2373: re-pairing an issue to the same live agent identity that holds its
    lease renews instead of re-claiming, so long waves stop expiring
    mid-flight. Everything else -- a free issue, a lease held by someone
    else, an expired or payload-less ref -- keeps the claim path. The rule
    lives here (not restated in `propose` or `execute`) so the control calls
    it instead of a copy of it (#1988).
    """
    payload = ((leases or {}).get(issue) or {}).get("payload") or {}
    if payload and not expired(payload) and payload.get("session_id") == identity:
        return "renew"
    return "claim"


def lease_cmd(issue: int, identity: str, leases: dict[int, dict]) -> str:
    """The lease command line for one pair, built from `lease_op`."""
    return f"bash scripts/issue-lease.sh {lease_op(issue, identity, leases)} {issue} {identity}"


def pair_lease_op(pair: dict) -> str:
    """The lease verb execute() must run for this pair.

    Pairs proposed before #2373 carry no `lease_op` and claim, as they always
    have -- a missing key must never become a renew.
    """
    return "renew" if pair.get("lease_op") == "renew" else "claim"


def already_landed(root: str, issue: int, symbols: list[str] | None = None) -> tuple[bool, str]:
    """Is this issue's work already on the integration ref? Returns (landed, why).

    The gap this closes is between merging a PR and closing its issue (#2092).
    `open_prs()` answers "is a PR open for this issue", which is false the moment
    the PR merges -- and the issue stays open until a human closes it by hand. So
    every merged PR left a window in which the dispatcher read finished work as
    fresh and handed it to an idle agent. On 2026-10-03 it proposed #2072, whose
    fix had been on main since 5f7f8b80, because PR #2078 was merged (so no open
    PR) and the issue body named no commit (so verify-fix-sha.sh had nothing to
    gate on).

    The two checks that settle it, per the issue -- deliberately NOT a sha search:

      * `git log --grep` misses work that landed keyed to a sibling issue number,
        and `merge-base --is-ancestor` misses a squash-merge. Both would report
        "not landed" for work that is plainly on main.

    So:

      1. a change record, `docs/changes/CHG-<N>-*.md`, present on the integration
         ref. Every merged change in this repo carries one (check-chg-record is a
         pre-commit gate), so its absence means nothing landed for this issue.
      2. the artefact the issue names, located by SYMBOL rather than by path or
         sha, so a fix that landed under a different issue number still counts.

    Both must hold. A change record alone can outlive its fix (a revert, or a
    record written before the work); a symbol alone can match an unrelated
    occurrence. Together they are the two halves the issue asks for.

    Fails OPEN (reports not-landed) when the integration ref cannot be read: the
    caller's other guards already fail closed for unreadable state, but this one
    gates on positive evidence of work, and inventing an UNKNOWN here would
    stall the queue on a transient git error. The distinction from #2003's
    settle check is deliberate and is recorded in the change record: that guard
    gates on the ABSENCE of delivery, where a false all-clear orphans a lease;
    this one gates on the PRESENCE of a fix, where a false "landed" merely defers
    work to a human-visible skip line.
    """
    ref = INTEGRATION_REF

    # 1. the change record, on the integration ref rather than the worktree, so a
    #    record that was written and then reverted does not read as landed.
    rc, out, _ = run(
        ["git", "ls-tree", "-r", "--name-only", ref, "--", "docs/changes/"], cwd=root
    )
    if rc != 0:
        return False, f"could not read {ref}'s docs/changes/ -- assuming not landed"
    prefix = f"docs/changes/CHG-{issue}-"
    records = [ln for ln in out.splitlines() if ln.startswith(prefix)]
    if not records:
        return False, f"no {prefix}*.md on {ref}"

    # 2. the artefact, by symbol. The caller supplies what the issue names.
    if not symbols:
        return False, (
            f"change record {records[0]} is on {ref}, but no symbol was supplied "
            "to confirm the artefact -- not calling it landed"
        )
    for sym in symbols:
        rc, _, _ = run(
            ["git", "grep", "-q", "-F", sym, ref, "--"], cwd=root
        )
        if rc != 0:
            return False, (
                f"change record {records[0]} is on {ref} but symbol "
                f"{sym!r} is not there"
            )

    return True, (
        "already landed: change record %s and %s both present on %s"
        % (records[0], ", ".join(symbols), ref)
    )


def open_prs(root: str, issue: int) -> list[int]:
    """Open PRs that mention `issue`. Empty list when it is clear.

    Lease state cannot stand in for this (#1980). An agent finishes, opens its
    PR and releases its lease; the freed lease then reads as a free issue and
    gets re-paired. On 2026-10-01 that proposal sent #1829 and #1964 to two
    agents while PR #1972 was open and unmerged against both.

    `--search` matches the PR body as well as the title, which is what we want:
    one PR legitimately covering two issues must be reported for both, and a
    title-only check would miss exactly the case that produced the duplicate.
    """
    rc, out, err = run(
        [
            "gh", "pr", "list",
            "--state", "open",
            "--search", str(issue),
            "--json", "number",
            "--limit", "20",
        ],
        cwd=root,
    )
    if rc != 0:
        # Fail open, not closed: a transient gh failure must not empty the
        # pool, which would look like "no free issues" and hide real work.
        print(f"dispatch: gh pr list failed for #{issue}: {err.strip()}",
              file=sys.stderr)
        return []
    try:
        rows = json.loads(out)
    except json.JSONDecodeError:
        return []
    return sorted({r["number"] for r in rows if "number" in r})


# --------------------------------------------------------------------------
# issues


def open_issues(root: str, limit: int) -> tuple[list[dict], list[dict]]:
    """Return (dispatchable, needs_human). The second list is reported, not
    silently dropped -- an issue that can never be dispatched should be
    visible, or it looks like the fleet simply never got to it."""
    rc, out, err = run(
        [
            "gh", "issue", "list",
            "--state", "open",
            "--limit", str(limit),
            "--json", "number,title,labels,body",
        ],
        cwd=root,
    )
    if rc != 0:
        print(f"dispatch: gh issue list failed: {err.strip()}", file=sys.stderr)
        return [], []
    try:
        rows = json.loads(out)
    except json.JSONDecodeError:
        return [], []
    issues: list[dict] = []
    human: list[dict] = []
    for r in rows:
        labels = {l["name"] for l in r.get("labels", [])}
        # Match billing language in the TITLE only. Scoping it to title+body
        # meant an issue merely *discussing* a billing failure was classified
        # as unfixable by an agent -- #1956 described how #1532's billing
        # refusal was a misdiagnosis, and the word "billing" in its
        # explanation was enough to hide a real, agent-workable CI defect.
        title = (r.get("title") or "").lower()
        rec = {"number": r["number"], "title": r["title"], "labels": sorted(labels),
               # #2158: the body is what names the files an issue touches, and
               # the conflict rule is now evaluated per issue. Without it every
               # issue looks like it touches everything.
               "body": r.get("body") or ""}
        if labels & NEEDS_HUMAN_LABELS or any(p in title for p in NEEDS_HUMAN_PHRASES):
            rec["why"] = "needs a human, not a patch (billing/account)"
            human.append(rec)
            continue
        if labels & SKIP_LABELS:
            continue
        if "in-progress" in labels:
            continue  # already being worked by something
        issues.append(rec)
    return issues, human


# --------------------------------------------------------------------------
# conflict check


def touches(cwd: str, dirs: list[str]) -> list[str]:
    """Which of `dirs` exist under this agent's working tree.

    An absent or non-directory cwd resolves to NOTHING. It has to: with a bare
    `os.path.join("", "src")` the path becomes the relative "src", which
    `isdir` then resolves against the PROCESS's working directory -- so every
    agent with an unreadable cwd appeared to hold every conflict directory in
    the repo. That was harmless while `busy_dirs` was computed and thrown away
    (#2112); the moment the conflict rule is enforced it blocks agents that hold
    nothing at all.
    """
    if not cwd:
        return []
    found = []
    for d in dirs:
        path = os.path.join(cwd, d)
        if os.path.isdir(path):
            found.append(d)
    return found


def branch_of(cwd: str) -> str:
    rc, out, _ = run(["git", "rev-parse", "--abbrev-ref", "HEAD"], cwd=cwd)
    return out.strip() if rc == 0 else ""


# --------------------------------------------------------------------------


def prompt_text(p: dict) -> str:
    """The instruction sent to the agent. One definition, used by the dry-run
    print and by execute(), so the two can never disagree about what an agent
    was told -- the drift that matters here is the lease identity, which has to
    match the claim on both paths. Note this string is DATA: it is shown to a
    human and passed to `herdr agent prompt`, never executed by this script.
    """
    return (
        f'#{p["issue"]}. {p["title"]}. '
        f"The lease on #{p['issue']} is held as {p['lease_identity']}; "
        f"use that same identity if you need to re-claim. "
        f"Run make landing-gate, then open a PR against github/main "
        f"and reply with the PR URL when it is open.\n\n"
        f"The turn is not finished until the work is ON THE REMOTE. Finishing "
        f"your edits, committing locally, or leaving files in a worktree all "
        f"count as NOT delivered: a worktree is disposable, so verified work "
        f"that never reaches github is lost, not saved. Push the branch and "
        f"open the PR BEFORE you report done. If you genuinely cannot finish, "
        f"say so explicitly and name what is unpushed -- do not report "
        f"success with work that only exists on this disk."
    )


def propose(include: list[int] | None, exclude: set[str] | None = None,
            conflict_dirs: list[str] | None = None) -> dict:
    exclude = exclude or set()
    # #2112: `--dirs` widens the conflict check. Default to the shipped set so
    # every existing caller is unaffected.
    conflict_dirs = list(conflict_dirs or DEFAULT_CONFLICT_DIRS)
    root = repo_root()
    if not root:
        print("dispatch: not inside a git repository", file=sys.stderr)
        sys.exit(2)

    fleet = agents()
    if not fleet:
        print("dispatch: no named agents (herdr unreachable, or none renamed)", file=sys.stderr)
        sys.exit(2)

    # #2112: `busy_dirs` was computed here and never read again, so the rule the
    # module docstring advertises -- "never propose a second agent into a
    # directory another running agent has already claimed" -- was not enforced.
    # It is enforced now, at the same place `busy_trees` is, and by the same
    # shape: an idle agent sitting in a tree that overlaps a non-idle agent's
    # conflict directories is blocked rather than proposed.
    #
    # #2112 also had `--dirs` in the usage docstring with no argparse entry, so
    # the documented invocation exited 2. It is a real flag now and widens
    # DEFAULT_CONFLICT_DIRS.
    busy_dirs: dict[str, list[str]] = {}
    for a in fleet:
        # #2112: this guard was INVERTED. `continue` skipped every agent that was
        # NOT idle/done, so busy_dirs ended up holding only idle and done agents
        # -- the opposite of the rule the comment above it describes, and the
        # opposite of `busy_trees` below, which counts an agent as busy precisely
        # when its status is NOT idle/done. A running agent therefore never
        # registered a busy directory: fix the rule and it still did not fire,
        # which is why this had to be corrected as well as enforced.
        if a["status"] in ("idle", "done") or not dg.is_live_status(a["status"]):
            continue
        for d in touches(a["cwd"], conflict_dirs):
            busy_dirs.setdefault(d, []).append(a["name"])

    # #2491: a worktree is busy while any live session occupies it, and an
    # errored/dead session does not. Evidence is the fleet snapshot plus the
    # trees claimed earlier in this run; an errored session must not block a
    # free worktree (the two states used to collapse into one).
    paired_trees: set[str] = set()

    # A nested worktree is a HARD SKIP, not a warning. An agent parked inside
    # another worktree's .worktrees/ chain is where the a/b session collision
    # lived: herdr reports it as a normal idle agent in a real-looking
    # directory, so neither a reader nor a positional pairing notices. The
    # earlier version printed a warning and dispatched anyway, which put #1905
    # into hermes-e5e87268 -- exactly the case the check exists to prevent.
    # Re-home the agent (or clear the chain) before it is dispatchable again.
    #
    # #2000: split by whether the recorded cwd still exists. BOTH lists are hard
    # skips -- the guard is unchanged and an agent in either state stays
    # undispatchable -- but they are reported separately because the remedy is
    # different and the old single line sent the operator hunting a directory
    # that was already gone. Nothing in the tree can restore a missing cwd, so
    # that case needs a pane restart, which is the operator's decision to make.
    skipped_nested = [a["name"] for a in fleet if a["nested"] and not a["cwd_missing"]]
    skipped_cwd_missing = [a["name"] for a in fleet if a["nested"] and a["cwd_missing"]]

    # Only `idle` is free. `done` means the agent finished and the operator has
    # not looked at it yet -- it is usually holding an open PR, or parked on a
    # question. Both states mean "ready for input", which is why an earlier
    # version treated them alike and then paired a `done` agent anyway: the
    # skip list was computed and printed but never applied to the filter, so
    # the warning contradicted the proposal on the screen directly below it.
    # Reading the agent is what clears `done`; re-running this script after
    # reading it is what makes the agent dispatchable.
    idle = [
        a for a in fleet
        if a["status"] == "idle" and not a["nested"] and a["name"] not in exclude
    ]
    skipped_done = [
        a["name"] for a in fleet
        if a["status"] == "done" and not a["nested"] and a["name"] not in exclude
    ]

    # ---- #2093: an idle agent whose last turn was REFUSED is not idle. ----
    #
    # Measured first: herdr's only vocabulary is {done, idle, working} (13 live
    # agents), so there is no status to distinguish this and the screen is the
    # only signal available. Detection is keyed on the harness's own transcript
    # marker, never on the provider's error text -- see the note above
    # REFUSED_MARKERS for the measurement that forces that choice.
    #
    # An unreadable screen leaves the agent in `idle` and says so, rather than
    # blocking on a guess: UNKNOWN must not be read as refused any more than as
    # clear. It is reported, not silently swallowed.
    refused: dict[str, str] = {}
    unreadable: list[str] = []
    for a in fleet:
        if a["status"] != "idle" or a["nested"] or a["name"] in exclude:
            continue
        screen = read_screen(a["name"])
        if screen is None:
            unreadable.append(a["name"])
            continue
        marker = refusal_from_screen(screen)
        if marker:
            refused[a["name"]] = marker
    idle = [a for a in idle if a["name"] not in refused]

    leases = held_leases(root)
    # A ref with no parseable lease payload is not a lease. That covers both an
    # expired lease and a ref left pointing at an unrelated commit (three claims
    # refs here hold an already-merged test commit, from before leases existed).
    # `expired()` alone would call those "live, unknown", which is how three
    # long-merged issues stayed out of the pool. #1988: the rule now lives in
    # `live_lease_numbers` so the tests exercise it instead of a copy of it.
    live = live_lease_numbers(leases)

    # #2373: who holds each live lease, by the identity a re-pair would use.
    # An issue whose live lease is held by an idle agent's OWN identity is
    # re-pairable to that holder with a renew, so a long wave does not expire
    # mid-flight. Held by anyone else it stays excluded -- the safety rule
    # above is unchanged for strangers.
    holder_of = {
        n: ((leases.get(n) or {}).get("payload") or {}).get("session_id", "")
        for n in live
    }
    idle_identities = {f"agent-{a['name']}" for a in idle}

    needs_human: list[dict] = []
    if include:
        candidates = [
            {"number": n, "title": "(seeded)", "labels": []} for n in include
        ]
    else:
        candidates, needs_human = open_issues(root, 40)

    free = [i for i in candidates if i["number"] not in live]
    # Live leases held by an idle agent's own identity travel with the free
    # pool through the guards below, then route back to their holder at
    # pairing time. Anything live-held by anyone else never leaves `live`.
    repairable = [
        i for i in candidates
        if i["number"] in live and holder_of.get(i["number"]) in idle_identities
    ]

    blocked = []
    pairs = []
    # An issue with an open PR is a hard skip, and it says which PR (#1980).
    # Leases alone cannot catch this: the agent that delivered the PR has
    # released its lease, so the issue reads as free. The skip is printed with
    # its reason because a silent skip is indistinguishable from a filter that
    # matched nothing -- which is how the duplicate reached the proposal before.
    covered: list[dict] = []
    still_free: list[dict] = []
    # #2092: an OPEN PR is not the only proof that work is in flight. The window
    # between a PR merging and its issue being closed by hand is the gap: open_prs
    # goes false the moment the PR merges, the lease is long gone, and the issue
    # reads as untouched work. So an already-landed check sits beside it.
    #
    # The symbols are named per issue where the issue body says what the artefact
    # is. An issue with neither a record nor a named symbol is untouched by
    # definition and stays dispatchable -- the failure mode to avoid is a filter
    # that swallows the queue.
    landed: list[dict] = []
    for issue in free + repairable:
        prs = open_prs(root, issue["number"])
        if prs:
            covered.append({
                "issue": issue["number"],
                "prs": prs,
                "claim_cmd": f"bash scripts/issue-lease.sh claim "
                             f"{issue['number']} <identity>",
                "why": "open PR #%s already covers it" % ", #".join(
                    str(p) for p in prs),
            })
            continue
        done, why = already_landed(
            root, issue["number"], LANDED_SYMBOLS.get(issue["number"])
        )
        if done:
            landed.append({
                "issue": issue["number"],
                "why": why,
                "claim_cmd": f"bash scripts/issue-lease.sh claim "
                             f"{issue['number']} <identity>",
            })
            continue
        still_free.append(issue)
    free = [i for i in still_free if i["number"] not in live]
    # The holder's own live-held survivors, grouped by the identity that may
    # renew them. Keyed by holder so no other agent can take them at pairing
    # time -- a stranger pairing here would race the holder's own wave.
    own_held: dict[str, list[dict]] = {}
    for held_issue in still_free:
        if held_issue["number"] in live:
            own_held.setdefault(holder_of[held_issue["number"]], []).append(held_issue)
    # Walk the two lists together, but do not let one busy agent consume an
    # issue: `continue` here used to skip the agent AND the issue it was zipped
    # to, so a single `done` neighbour sharing a worktree silently ate the only
    # free issue and the two clean agents behind it were never reached.
    remaining = list(free)
    for agent in idle:
        tree_key = dg.real_path(agent["cwd"])
        if tree_key and any(dg.same_worktree(agent["cwd"], seen) for seen in paired_trees):
            blocked.append(
                {"issue": "-", "why": f"agent {agent['name']} shares a busy worktree"}
            )
            continue
        if tree_key:
            others = [
                a for a in fleet
                if a["name"] != agent["name"]
                and dg.is_live_status(a["status"])
                and dg.same_worktree(a["cwd"], agent["cwd"])
            ]
            if others:
                named = ", ".join(f"{a['name']} (status={a['status']})" for a in others)
                blocked.append(
                    {
                        "issue": "-",
                        "why": (
                            f"agent {agent['name']} shares a worktree with live "
                            f"session: {named}"
                        ),
                    }
                )
                continue
        # #2003: an idle agent whose worktree holds unmerged commits or an
        # uncommitted tree is NOT free capacity -- it is unfinished work that
        # nobody has reviewed. Dispatching over it is how an agent's branch gets
        # clobbered and how #2046 got re-dispatched after it had already landed.
        # The repo that owns the worktree is resolved from its own git metadata
        # (see scripts/dispatch_worktree.py) because the fleet spans two
        # checkouts of the same remote and asking the wrong one answers
        # "0 unmerged" for every branch.
        facts = dt.in_flight_or_none(agent["cwd"])
        if facts is None:
            # No cwd on this agent row at all (a stubbed fleet, or a plan built
            # without one). Nothing to judge, so do not invent a reason to skip.
            pass
        elif facts["in_flight"]:
            # #2174: "has unmerged commits" is not the same as "has work in
            # flight". Ask whether a PR already DELIVERED this branch before
            # excluding the agent -- otherwise a merged agent is excluded from
            # all new work, permanently, and the fleet reads as idle while the
            # queue sits undispatched. Measured on 2026-10-05: 9 of 10 agents
            # held out this way with 13 free issues.
            delivered, why_delivered = dt.delivered_by_mainline(agent["cwd"])
            if delivered:
                # The commits are accounted for. Uncommitted files are NOT: they
                # exist nowhere else, so a dirty tree still blocks.
                if facts["dirty"]:
                    blocked.append({
                        "issue": "-",
                        "why": (f"agent {agent['name']} has {facts['dirty']} uncommitted "
                                f"change(s) on {facts['branch']} in {facts['repo']} "
                                f"-- commit or stash first"),
                    })
                    continue
            else:
                blocked.append(
                    {
                        "issue": "-",
                        "why": (
                            f"agent {agent['name']} has work in flight "
                            f"({facts['unmerged']} unmerged commit(s), "
                            f"{facts['dirty']} uncommitted) on {facts['branch']} "
                            f"in {facts['repo']} -- review or land it first"
                            f" [{why_delivered}]"
                        ),
                    }
                )
                continue
        elif facts["unknown"]:
            blocked.append(
                {
                    "issue": "-",
                    "why": (
                        f"agent {agent['name']} worktree state UNKNOWN "
                        f"(owning repo or {BRANCH_REF} unreadable) -- not "
                        f"assumed clean"
                    ),
                }
            )
            continue
        if not remaining and not any(own_held.values()):
            break
        identity = f"agent-{agent['name']}"
        # #2373: the holder's own live-held issues pair first -- to the holder,
        # with a renew. They are not in `remaining`, so no other agent can
        # take them; the clash scan below still applies, so a conflicting wave
        # blocks rather than collides.
        held_mine = own_held.get(identity, [])
        scan = held_mine + remaining
        if not scan:
            continue
        # #2158: the conflict rule is evaluated PER ISSUE here, where the issue
        # is in hand. It used to be evaluated per AGENT from `agent["cwd"]`, so
        # it asked "does this worktree contain src/" -- true for all ten, always
        # -- rather than "will these two agents edit the same thing". One
        # non-idle agent therefore excluded the other nine for as long as it
        # ran, and an issue confined to scripts/ was blocked by an agent working
        # in src/. The 41.7% semantic-conflict rate the rule was built for is
        # about SHARED files, and this is the only place that can see them.
        #
        # It fails CLOSED. `issue_dirs` returns None when the issue names no
        # resolvable source, and None means "clashes with every conflict
        # directory" -- the pre-#2158 behaviour, deliberately. A gate that
        # invents "no conflict" from an unreadable list is a silent hole, which
        # is the direction #2108 and #2124 both got wrong in the same week.
        clash_agents: set[str] = set()
        first_free: dict | None = None
        for candidate in scan:
            mine = issue_dirs(root, candidate.get("body") or "",
                              conflict_dirs)
            if mine is None:
                targets = set(conflict_dirs)      # unknown -> everything
            else:
                targets = mine
            hit = sorted(targets & set(busy_dirs))
            if hit:
                names = sorted({n for d in hit for n in busy_dirs[d]
                                if n != agent["name"]})
                clash_agents.add(
                    f"#{candidate['number']} (touches {sorted(targets)}) "
                    f"already claimed by {names or ['a busy agent']}"
                )
            elif first_free is None:
                # The first issue this agent CAN take. Recorded rather than
                # taken here, because a clashing issue earlier in the list must
                # not disqualify the agent -- it must only be skipped. Blocking
                # the whole agent because one issue clashes re-creates the
                # fleet-wide stall #2158 is about, one issue at a time.
                first_free = candidate
        if first_free is None:
            blocked.append({
                "issue": "-",
                "why": f"agent {agent['name']} would clash on "
                       + "; ".join(sorted(clash_agents)),
            })
            continue
        if first_free in held_mine:
            held_mine.remove(first_free)
        else:
            remaining.remove(first_free)
        issue = first_free
        pair = {
            "agent": agent["name"],
            "pane_id": agent["pane_id"],
            "worktree": agent["cwd"],
            "issue": issue["number"],
            "title": issue["title"],
            "lease_identity": identity,
            "warnings": [],
        }
        pair["lease_op"] = lease_op(issue["number"], identity, leases)
        pair["claim_cmd"] = lease_cmd(issue["number"], identity, leases)
        # The exact argv execute() runs, so a dry-run line is copy-pasteable
        # and nothing on screen can be mistaken for an instruction to obey.
        pair["run_cmd"] = (
            f"scripts/dispatch.py --execute --only {issue['number']} "
            f"--exclude {' '.join(sorted(exclude))}".rstrip()
        )
        pair["prompt_only"] = (
            f"scripts/prompt_agent.sh {agent['name']} {agent['cwd']} "
            f"'{prompt_text(pair)}'"
        )
        pairs.append(pair)
        if tree_key:
            paired_trees.add(agent["cwd"])

    # Whatever is left over genuinely had no agent. `remaining` -- not
    # `free[len(idle):]` -- because agents skipped for a busy worktree do not
    # consume an issue.
    for issue in remaining:
        blocked.append({"issue": issue["number"], "why": "no idle agent"})
    # #2373: live-held work its holder never re-paired (holder blocked, or the
    # issue clashed) is reported with its renew line -- not silently dropped.
    # The lease is still live, so the operator (or the next wave) renews it by
    # hand rather than re-claiming over it.
    for ident in sorted(own_held):
        for held_issue in own_held[ident]:
            blocked.append({
                "issue": held_issue["number"],
                "why": (
                    f"lease held by {ident}; holder not paired -- renew by hand: "
                    f"bash scripts/issue-lease.sh renew "
                    f"{held_issue['number']} {ident}"
                ),
            })

    return {
        "root": root,
        "fleet": fleet,
        "idle_count": len(idle),
        "skipped_nested": skipped_nested,
        "skipped_cwd_missing": skipped_cwd_missing,
        "skipped_done": skipped_done,
        # #2093: its own skip reason, so --execute cannot print `done` over it.
        "skipped_refused": refused,
        "skipped_screen_unreadable": unreadable,
        "excluded": sorted(exclude),
        "leases_live": sorted(live),
        "conflict_dirs": conflict_dirs,
        "proposals": pairs,
        "unassigned": blocked,
        "covered": covered,
        "landed": landed,
        "needs_human": needs_human,
    }


def render(rep: dict) -> None:
    print("fleet: %d idle of %d" % (rep["idle_count"], len(rep["fleet"])))
    for a in rep["fleet"]:
        print(f"  {a['name']:3} {a['status']:8} {a['cwd'].split('/')[-1]}")
    if rep.get("skipped_nested"):
        print(
            "  SKIPPED (nested worktree, live — re-home before dispatch): "
            + ", ".join(rep["skipped_nested"])
        )
    if rep.get("skipped_cwd_missing"):
        # #2000: a distinct line, because the remedy is distinct. The old
        # single "nested worktree, re-home before dispatch" line sent the
        # operator looking for a directory that no longer existed.
        print(
            "  SKIPPED (nested worktree, cwd MISSING — the recorded path is gone;"
            " nothing here can restore it, so this needs a pane restart): "
            + ", ".join(rep["skipped_cwd_missing"])
        )
    if rep.get("skipped_done"):
        print(
            "  SKIPPED (finished, not free -- may still hold an open PR): "
            + ", ".join(rep["skipped_done"])
        )
    # #2093. herdr says `idle` for an agent whose turn was killed by a provider
    # refusal, so `idle` here means "was refused", not "ready for input". A
    # re-prompt does not clear a rate limit -- that is what cost two turns on
    # #2062 -- so this names the blocker and says not to prompt.
    for who, marker in (rep.get("skipped_refused") or {}).items():
        print(
            f"  SKIPPED ({who}: provider REFUSED its last turn -- {marker!r}.) "
            "It is not idle, it cannot run; do NOT re-prompt. Re-prompting does "
            "not clear the limit. The turn has to be re-sent once the provider "
            "does."
        )
    if rep.get("skipped_screen_unreadable"):
        print(
            "  UNKNOWN (screen unreadable, refused-vs-idle undetermined -- check by "
            "hand): " + ", ".join(rep["skipped_screen_unreadable"])
        )
    if rep.get("excluded"):
        print("  excluded by you: " + ", ".join(rep["excluded"]))
    if rep["leases_live"]:
        print(f"leases held: {', '.join('#' + str(n) for n in rep['leases_live'])}")
    else:
        print("leases held: none")
    print()
    if not rep["proposals"]:
        print("no dispatch proposed (see unassigned below)")
    for p in rep["proposals"]:
        print(f"--- {p['agent']} -> #{p['issue']} {p['title']}")
        for w in p["warnings"]:
            print(f"    ! {w}")
        print(f"    to run:  {p['run_cmd']}")
        print(f"    lease:   {p['claim_cmd']}")
        print()
    if rep.get("covered"):
        print("skipped, already has an open PR (leases are free, the work is not):")
        for c in rep["covered"]:
            print(f"  #{c['issue']}  {c['why']}")
            print(f"      to claim anyway: {c['claim_cmd']}")
    # #2092: a SEPARATE line from the open-PR skip above, and it says which check
    # fired. One line for both would make "refused correctly" and "matched
    # nothing" the same string, which is the failure the open-PR skip's own
    # comment warns about: a skip you cannot explain is a filter you cannot trust.
    if rep.get("landed"):
        print("skipped, ALREADY LANDED on the integration ref "
              "(PR merged, issue not yet closed):")
        for c in rep["landed"]:
            print(f"  #{c['issue']}  {c['why']}")
            print(f"      close the issue, or claim anyway: {c['claim_cmd']}")
    if rep["unassigned"]:
        print("unassigned:")
        for u in rep["unassigned"]:
            print(f"  #{u['issue']}  {u['why']}")
    if rep.get("needs_human"):
        print("needs a human, never dispatched:")
        for h in rep["needs_human"]:
            print(f"  #{h['number']}  {h['title']}")
    print(
        "\nnothing above ran. To dispatch, re-run the 'to run' line, or add\n"
        "--execute to dispatch every safe pair at once.\n"
        "Which issue matters, and reviewing what comes back, stay yours --\n"
        "see docs/project/WORKFLOWS.md."
    )


def unsettled(agent: str, worktree: str, issue: int, before: set[str] | None) -> tuple[bool, str]:
    """Is this agent's turn finished but its work unreachable?

    A turn that ends is not a delivery. On 2026-10-01 two agents finished
    verified, correct work and left it where one `git gc` from gone: three
    commits in a nested worktree with no remote (#1495), and nine uncommitted
    files in a pool worktree (#1479). Neither had a PR. Both were found by
    reading the tree, not by the dispatcher, which had reported success.

    So the success condition is reachability, not "the turn stopped":

      REACHABLE  a branch or PR for this issue exists on the remote
      UNSETTLED  the agent is done/idle and nothing is on the remote
      UNKNOWN    status unreadable -- never silently counted as fine

    `before` is the remote-ref snapshot taken at dispatch time; a ref that
    appeared since is the work landing. UNKNOWN is returned rather than False
    because an unreadable status must not read as delivered -- the same
    direction that orphaned #1966.
    """
    # #2003: a DISPATCH-time snapshot that failed must never read as "nothing was
    # there before, so everything is new". The caller passes None for that, because
    # `before = set()` on a failed snapshot is indistinguishable from a genuinely
    # empty remote -- and against a remote holding main and every claim ref, every
    # ref then reads as newly appeared, so a settled agent with NOTHING pushed is
    # called REACHABLE. That is this issue's own failure reached through the other
    # end of the same wire, and a network blip at dispatch would have disabled the
    # guard silently. Fail closed, like every other unreadable here.
    if before is None:
        return True, ("the dispatch-time remote snapshot could not be taken, so "
                      "reachability is UNKNOWN -- not assumed")

    rc, out, _ = run(["git", "ls-remote", "--heads", "github"], cwd=worktree)
    if rc != 0:
        return True, "could not read the remote; reachability UNKNOWN, not assumed"
    now = set(out.split())
    if now != before:
        new = len(now - before)
        return False, f"reachable -- {new} remote ref(s) appeared since dispatch"

    live = current_status(agent)
    if live is None:
        return True, "agent status unreadable and nothing on the remote; verify by hand"
    if live not in ("idle", "done"):
        return True, f"agent is {live}; still in flight, not settled yet"

    # #2093: a REFUSED turn is unsettled for a different reason than a finished
    # one, and the old advice was actively wrong here. "Ask it to push and open
    # a PR" presumes work exists in the worktree. On a refusal the turn died
    # before writing anything, so there is nothing to push -- asking an agent to
    # push work that was never written is advice that cannot be followed. This
    # said exactly that on #2062, where the settle check fired correctly and
    # then told the operator to do something impossible.
    #
    # The remote is checked FIRST and unconditionally: reaching here means
    # nothing is on it, so this is a message about a missing turn, not about
    # unpushed work.
    screen = read_screen(agent)
    if screen is not None:
        marker = refusal_from_screen(screen)
        if marker:
            return True, (
                f"agent is {live} only because its turn was REFUSED by the provider"
                f" ({marker!r}); NOTHING for #{issue} is on the remote because"
                " nothing was ever written. There is no work in the worktree to"
                " push -- do not ask it to. The turn has to be re-sent once the"
                " provider stops refusing; a re-prompt now fails identically."
            )
    return True, (
        f"agent is {live} and NOTHING for #{issue} is on the remote. "
        f"Ask it to push and open a PR, or the work dies with the worktree."
    )


def execute(rep: dict) -> int:
    """Claim and prompt each proposal. Every step reports its own result.

    A proposal that carries a warning is still dispatched -- the warning is
    information, not a veto -- but it is printed again here so a nested
    worktree cannot slip past unread. Claim first, prompt second: if the claim
    loses the CAS race the prompt is never sent, so two dispatchers running at
    once cannot double-claim an issue and leave an agent working an unowned
    task.

    RE-READS AGENT STATUS PER PROPOSAL (#1966). The report's fleet snapshot was
    taken once, before any prompt was sent, so within a single run -- and across
    runs in the same sitting -- an agent dispatched earlier in the loop still
    reads `idle` and gets paired again. The second prompt REDIRECTS the first
    mid-turn: the agent works the later issue and the earlier one is left leased
    with nothing running on it. That orphan is invisible afterwards -- the lease
    is held, the agent is busy, and no step reports a failure. Observed twice on
    2026-10-01 (#1966, then #1979).

    So the status is re-read immediately before each prompt, and an agent this
    loop has already dispatched is skipped outright.

    Returns the number of pairs actually dispatched (0 = nothing ran). #2157:
    the caller uses this to decide the exit code and the final message -- 0
    means the operator must NOT see `done`.
    """
    already: set[str] = set()
    dispatched: list[tuple[str, str, int, set[str]]] = []
    for p in rep["proposals"]:
        # #2373: the pair's own lease verb -- renew when propose() re-paired
        # the holder, claim otherwise (and for pre-#2373 pairs with no key).
        op = pair_lease_op(p)
        print(f"=== {p['agent']} -> #{p['issue']} {p['title']}")
        for w in p["warnings"]:
            print(f"    ! {w}")

        # Skip an agent this run already dispatched, or one that has since
        # started work on something else. Both produce the redirect above.
        if p["agent"] in already:
            print(f"    SKIPPED -- {p['agent']} was already dispatched by this run;"
                  " a second prompt would redirect the first")
            print(f"    lease:   bash scripts/issue-lease.sh {op} {p['issue']} "
                  f"{p['lease_identity']}   (run separately)")
            print()
            continue
        # #2093: the status check below cannot see a refusal -- herdr reports
        # `idle`. The screen is re-read here, at the last moment before the
        # prompt, for the same reason the status is: the fleet snapshot is
        # taken once and goes stale. Prompting a refused agent is the exact
        # mistake this exists to stop, and it does not work -- a second prompt
        # does not clear a rate limit.
        #
        # An UNREADABLE screen does NOT block the prompt. An earlier version
        # skipped on it, on the reasoning that refusing to guess is safest --
        # and that broke dispatch_double_dispatch_control.py, whose stub returns
        # empty output for `herdr agent read`, so the agent was never prompted
        # and the #1966 orphan it exists to catch went unobserved. That is the
        # false-clear direction again: an unreadable screen is not evidence of a
        # refusal, so it must not manufacture one into a block. It is reported
        # (fleet scan) and the prompt proceeds on the status alone, exactly as
        # it did before this change.
        screen = read_screen(p["agent"])
        if screen is not None:
            marker = refusal_from_screen(screen)
            if marker:
                print(f"    SKIPPED -- {p['agent']}: its last turn was REFUSED by the"
                      f" provider ({marker!r}). This is not an idle agent with work"
                      " outstanding, it is an agent that cannot run. Do NOT re-prompt:"
                      " the limit is provider-side and another prompt fails identically.")
                print(f"    what to do: wait out the limit, or switch model/provider on"
                      f" {p['agent']}, then re-send. Nothing was written, so there is"
                      " nothing to push and nothing to salvage.")
                print()
                continue

        live = current_status(p["agent"])
        if live is not None and live not in ("idle", "done"):
            print(f"    SKIPPED -- {p['agent']} is {live}, not idle; prompting would"
                  " redirect the turn in flight")
            print(f"    lease:   bash scripts/issue-lease.sh {op} {p['issue']} "
                  f"{p['lease_identity']}   (run separately)")
            print()
            continue

        rc, out, err = run(["bash", "scripts/issue-lease.sh", op, str(p["issue"]), p["lease_identity"]])
        if rc != 0:
            if op == "renew":
                # #2373: a renewal that fails (wrong owner, released or expired
                # lease) is LOUD and never prompts. The issue is not this
                # agent's work, so prompting would send it into someone else's
                # (or nobody's) lease -- stale ownership masquerading as active
                # work. The lease's own words plus a verify line, not silence.
                print(f"    renew FAILED (exit {rc}) -- NOT dispatching {p['agent']}")
                print("    " + (err or out).strip().replace("\n", "\n    "))
                print(f"    The lease on #{p['issue']} is NOT held as "
                      f"{p['lease_identity']} (wrong owner, or it was released "
                      f"or expired) -- do NOT treat this issue as paired. "
                      f"Verify by hand: "
                      f"bash scripts/issue-lease.sh status {p['issue']}")
                continue
            # 1 = another session won the ref. Not an error: the CAS did its job.
            print(f"    claim REFUSED (exit {rc}) -- not dispatching")
            print("    " + (err or out).strip().replace("\n", "\n    "))
            continue
        print(f"    {('renewed' if op == 'renew' else 'claimed')} as {p['lease_identity']}")

        # Snapshot the remote refs BEFORE the prompt, so the settle pass can
        # tell "the work landed" from "the turn ended". Snapshotting after
        # would compare the work to itself and always call it reachable.
        #
        # `set(out.split())` splits on ALL whitespace, so a line
        # "sha\trefs/heads/x" becomes two tokens. Both sides must be tokenised
        # the same way or they can never be equal and every case reads
        # REACHABLE.
        rc0, out0, _ = run(["git", "ls-remote", "--heads", "github"], cwd=p["worktree"])
        # None, not set(): an empty set is a real reading of an empty remote, and
        # the settle pass must be able to tell "I saw nothing there" from "I could
        # not look" (#2003). Stashing set() here is what made a failed snapshot
        # read as a false all-clear.
        before = set(out0.split()) if rc0 == 0 else None
        if before is None:
            print(f"    NOTE: the pre-prompt remote snapshot failed for #{p['issue']} "
                  "-- the settle check cannot tell what landed and will report UNSETTLED")

        rc, out, err = run(
            ["herdr", "agent", "prompt", p["agent"], prompt_text(p)],
            cwd=p["worktree"],
        )
        if rc != 0:
            # The lease is held but the agent was not prompted: release it, or
            # the issue sits locked for six hours with nothing running.
            print(f"    PROMPT FAILED (exit {rc}) -- releasing the lease")
            run(["bash", "scripts/issue-lease.sh", "release", str(p["issue"]), p["lease_identity"]])
            print("    " + (err or out).strip()[:400])
            continue
        already.add(p["agent"])
        dispatched.append((p["agent"], p["worktree"], p["issue"], before))
        print(f"    dispatched to {p['agent']} in {p['worktree']}")
        print()

    # The turn ending is not the work landing. Snapshot the remote refs BEFORE
    # prompting (above, per dispatch) so the settle pass can tell "reachable"
    # from "done and gone" -- the #1495 and #1479 near-losses.
    #
    # #2157: `done` is printed ONLY when at least one pair actually ran. When
    # zero pairs dispatched, the operator is told so plainly and pointed at the
    # `unassigned:` block above -- the same reasons the dry-run prints, which
    # the execute path used to compute and then throw away. The message and the
    # exit code must agree: a success word over a no-op is how a queue looks
    # tended for 40 minutes while it drains nothing.
    if not dispatched:
        print("dispatched NOTHING. No agent was prompted and no lease was taken.")
        print("Every pair was blocked. The reasons are the 'unassigned:' block the")
        print("dry-run prints -- fix a blocker (or free an agent) and re-run.")
        print("'done' means at least one pair ran.")
        # #2157: print the same unassigned block the dry-run prints. The execute
        # path used to compute these reasons and throw them away, so the only
        # honest output was on a code path the operator did not run.
        if rep.get("unassigned"):
            print("\nunassigned:")
            for u in rep["unassigned"]:
                print(f"  #{u['issue']}  {u['why']}")
        return 0
    print("done. check progress with:  herdr agent list")
    if dispatched:
        print("\n=== settle check: is the work reachable, or did the turn just end? ===")
        for agent, wt, issue, before in dispatched:
            bad, why = unsettled(agent, wt, issue, before)
            tag = "UNSETTLED" if bad else "REACHABLE"
            print(f"  {tag:10s} {agent} #{issue}: {why}")
        if any(unsettled(a, w, i, b)[0] for a, w, i, b in dispatched):
            print(
                "\n  A settled turn with nothing on the remote is how today's two\n"
                "  near-losses happened. Re-prompt the agent to push and open a PR,\n"
                "  or take the work yourself before the worktree goes."
            )
    return len(dispatched)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--json", action="store_true", help="machine-readable output")
    ap.add_argument("--include", type=int, nargs="+", help="seed specific issue numbers")
    ap.add_argument(
        "--execute",
        action="store_true",
        help="actually claim and prompt; without this it only prints (default)",
    )
    ap.add_argument(
        "--exclude",
        nargs="*",
        default=[],
        metavar="AGENT",
        help="agent names never to dispatch (e.g. your own pane's agent)",
    )
    ap.add_argument(
        "--only",
        type=int,
        nargs="+",
        metavar="ISSUE",
        help="dispatch exactly these issues, ignoring the open-issue scan",
    )
    ap.add_argument(
        "--dirs",
        nargs="+",
        default=None,
        metavar="DIR",
        help="conflict directories to treat as claimed (default: "
             + ",".join(DEFAULT_CONFLICT_DIRS) + ")",
    )
    args = ap.parse_args()

    if not have("herdr"):
        print("dispatch: herdr not on PATH", file=sys.stderr)
        return 2
    if not have("gh"):
        print("dispatch: gh not on PATH", file=sys.stderr)
        return 2

    seed = args.only if args.only else args.include
    rep = propose(seed, exclude=set(args.exclude), conflict_dirs=args.dirs)
    if args.execute:
        # #2157: the exit code is driven by what execute() ACTUALLY did, not by
        # whether proposals were computed. Zero dispatches = exit 1, so the code
        # agrees with the "dispatched NOTHING" message.
        n = execute(rep)
        return 0 if n > 0 else 1
    if args.json:
        print(json.dumps(rep, indent=2))
    else:
        render(rep)
    return 0 if rep["proposals"] else 1


if __name__ == "__main__":
    sys.exit(main())
