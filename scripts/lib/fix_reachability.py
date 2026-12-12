#!/usr/bin/env python3
"""fix_reachability — has this issue's fix already landed on the mainline?

WHY THIS EXISTS
#1990: `issue-lease.sh claim` answers "is anyone working this right now", never
"is this already done". So the queue handed out solved work: six seeded issues in
a row reached an agent whose fix was already on github/main. The instance was
#1912 (found by agent d2 after a dispatch). The other two existing nets each
cover a different hole — the lease covers concurrent duplicates, and
verify-fix-sha.sh covers a fix cited on the wrong line — and nobody covered
"did it land at all".

RESOLVE BY CONTENT, NOT BY SHA
A sha cannot be grepped for. A squash-merge or rebase mints a new commit id
carrying the same patch, so the sha in an issue body goes stale the moment the
work lands by any route other than a fast-forward. `verify-fix-sha.sh` already
solved this with `git patch-id --stable`, and this module follows the same
discipline rather than inventing a second answer: a cited sha counts as landed
when its PATCH is on the line, not when its id is.

FAIL OPEN, ALWAYS
The one thing this module must never do is turn "I could not tell" into "already
done" (#2002's lesson). Every uncertain path returns UNKNOWN, and UNKNOWN never
refuses a lease. Refusing on an unreadable input blocks real work behind a
verification failure nobody can see; granting on one costs a dispatch. That
asymmetry is the whole design.

The three verdicts:
  LANDED  — the fix is provably on the line. A caller may refuse a lease.
  OPEN    — the issue is provably not covered (or names no fix at all).
  UNKNOWN — it could not be established. Never refuses.

USAGE
    from fix_reachability import reachability
    v = reachability(repo_root, issue=1912)
    if v.landed: ...   # v.landed is False for OPEN and UNKNOWN alike
"""
from __future__ import annotations

import json
import os
import re
import sys
from dataclasses import dataclass

# The bounded, non-interactive runner lives beside this module (#2639). It is
# imported by path rather than by package because this file is loaded both by
# `issue_lease.py` (which has already put scripts/lib on sys.path) and directly
# through an importlib spec by the control tests.
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bounded_run import StepTimeout  # noqa: E402
from bounded_run import run as bounded_run  # noqa: E402

DEFAULT_REF = "github/main"

# Fix-CLAIM language. Narrowing to claims is verify-fix-sha.sh's discipline and
# it matters here for the same reason: a sha quoted as evidence in a thread is
# context, while "fixed in <sha>" is a claim about where the fix lives.
_CLAIM = re.compile(
    r"(fixed in|fixes|fixed by|resolved by|addressed by|landed in|closed by|via)"
    r"[^0-9a-f]{0,40}([0-9a-f]{7,40})",
    re.I,
)
_ANY_SHA = re.compile(r"\b[0-9a-f]{7,40}\b")


@dataclass
class Verdict:
    """The outcome of one reachability question. `landed` is deliberately the
    only field a caller needs, and it is False for UNKNOWN — so a caller that
    reads just `.landed` still fails open."""

    status: str  # LANDED | OPEN | UNKNOWN
    detail: str = ""
    landed_as: str = ""  # the commit on the line carrying the fix's patch

    @property
    def landed(self) -> bool:
        return self.status == "LANDED"


def _git(repo: str, *args: str, check: bool = False,
         stdin: str | None = None):
    """A bounded git call (#2639): UNKNOWN, never a hang, is this module's rule.

    The caller decides what an unreadable answer means. A `StepTimeout` is not
    caught here on purpose — `reachability()` turns it into UNKNOWN, and every
    other caller of this helper is already inside that function.
    """
    return bounded_run(["git", "--no-optional-locks", *args], cwd=repo,
                       check=check, input=stdin)


def _resolve_mainline(repo: str, ref: str) -> tuple[str | None, str]:
    """Resolve `ref` to a FULL refname by ASKING the one owner (#2462).

    This function used to carry a hand-ported copy of scripts/lib/mainline.sh's
    #1470 rule — remote-tracking ref, then the shadow test, then the local-branch
    refusal. Two implementations of one rule are free to drift, and the Python
    half ran on the lease claim path, where a wrong LANDED/UNKNOWN is expensive.
    So it now runs the resolver and reads its record: one rule, two runtimes, and
    `tests/unit/check_check_family.sh` fails if this stops asking.
    """
    lib = os.path.join(os.path.dirname(os.path.abspath(__file__)), "mainline.sh")
    if not os.path.exists(lib):
        return None, ("scripts/lib/mainline.sh is missing — cannot resolve %r safely" % ref)
    try:
        proc = bounded_run(["bash", lib, "resolve", ref], cwd=repo)
    except StepTimeout as e:
        # The resolver is bounded too (#2639). "Could not tell" is UNKNOWN, which
        # never refuses a lease — the same fail-open rule as every other input.
        return None, f"could not resolve {ref}: {e}"
    fields = (proc.stdout.rstrip("\n").split("\t") + [""] * 5)[:5]
    state, _name, full, _source, reason = fields
    if state == "OK" and full:
        return full, ""
    # SHADOWED and MISSING are both UNKNOWN — never LANDED, never a verdict through
    # a name that answers about another commit.
    return None, reason or (f"cannot resolve {ref} — fetch it first")


def _patch_id(repo: str, rev: str) -> str:
    """The patch-id of a commit, the identity that survives a rebase/squash."""
    r = _git(repo, "show", "--pretty=format:", rev)
    if r.returncode != 0:
        return ""
    pid = _git(repo, "patch-id", "--stable", stdin=r.stdout)
    if pid.returncode != 0:
        return ""
    return pid.stdout.split()[0] if pid.stdout.split() else ""


def _patch_index(repo: str, ref: str) -> dict[str, str]:
    """patch-id -> commit sha for the last 500 non-merge commits on the line.

    Bounded on purpose: this runs inside a claim, which is on the dispatch
    path, and an unbounded `git log -p` over a 3000-commit history would make
    every claim pay for a full repack. The bound is verify-fix-sha.sh's.
    """
    r = _git(repo, "log", "-p", "--no-merges", "--format=commit %H", "-n", "500", ref)
    if r.returncode != 0:
        return {}
    ids = _git(repo, "patch-id", "--stable", stdin=r.stdout)
    index: dict[str, str] = {}
    for line in ids.stdout.splitlines():
        parts = line.split()
        if len(parts) >= 2:
            index[parts[0]] = parts[1]
    return index


def _issue_text(repo: str, issue: int) -> tuple[str | None, str]:
    """The issue body plus its comments, or (None, why) when unreadable."""
    r = _git(repo, "rev-parse", "--show-toplevel")  # noqa: F841 - keeps cwd honest
    try:
        out = bounded_run(
            ["gh", "issue", "view", str(issue), "--json", "body,comments,state"],
            cwd=repo,
        )
    except (OSError, FileNotFoundError):
        return None, "the gh CLI is not available"
    except StepTimeout as e:
        # gh used to be unbounded here — no timeout, and it inherited the
        # caller's stdin. On the claim path that is the hang of #2639.
        return None, str(e)
    if out.returncode != 0:
        # Name the failure. A stub that exits non-zero for its own reasons looks
        # identical to a missing gh unless its stderr is passed through, and the
        # control then fails open "for the wrong reason" — a passing-looking
        # suite that never exercised the gate.
        detail = (out.stderr or out.stdout or "").strip().splitlines()
        tail = detail[-1] if detail else f"gh exited {out.returncode}"
        return None, f"could not read issue #{issue} via gh ({tail})"
    try:
        data = json.loads(out.stdout)
    except json.JSONDecodeError:
        return None, f"gh returned unreadable JSON for issue #{issue}"
    parts = [data.get("body") or ""]
    parts += [c.get("body") or "" for c in (data.get("comments") or [])]
    return "\n".join(parts), ""


def _landed_change_record(repo: str, full_ref: str, issue: int) -> str | None:
    """The `CHG-<issue>-*.md` path on the line, or None if there is none.

    Asked of the *tree*, not the working copy: the question is what has landed,
    so an uncommitted local record must not read as evidence. The glob is done
    with `ls-tree` rather than a path check for the same reason — the file has
    to exist on the line, not on this disk.
    """
    r = _git(repo, "ls-tree", "--name-only", full_ref, "docs/changes/")
    if r.returncode != 0:
        return None
    for line in r.stdout.splitlines():
        name = line.rsplit("/", 1)[-1]
        if name.startswith(f"CHG-{issue}-") and name.endswith(".md"):
            return line
    return None


def reachability(repo: str, issue: int, ref: str = DEFAULT_REF) -> Verdict:
    """Is this issue's fix already on `ref`? LANDED / OPEN / UNKNOWN.

    The bounded steps (#2639) can raise `StepTimeout` anywhere below — a `git log`
    over a huge history is as unbounded as a network read. Every one of them is
    "could not tell", which is UNKNOWN and never refuses a lease.
    """
    try:
        return _reachability(repo, issue, ref)
    except StepTimeout as e:
        return Verdict("UNKNOWN",
                       f"the reachability probe ran out of time: {e}")


def _reachability(repo: str, issue: int, ref: str = DEFAULT_REF) -> Verdict:
    """`reachability`, with the caller's timeout policy left to the wrapper above."""
    full, shadow = _resolve_mainline(repo, ref)
    if full is None:
        return Verdict("UNKNOWN", shadow)

    text, why = _issue_text(repo, issue)
    if text is None:
        # Unreadable input must never read as "already done" (#2002).
        return Verdict("UNKNOWN", why)

    claimed: list[str] = []
    for m in _CLAIM.finditer(text):
        sha = m.group(2)
        if sha not in claimed:
            claimed.append(sha)

    if not claimed:
        # No fix sha cited. Before concluding OPEN, ask the one content signal
        # that needs no sha at all: has a change record for THIS ISSUE landed on
        # the line? `CHG-<issue>-*.md` is addressed by issue number, so it
        # survives any rebase or squash of the work it records.
        #
        # This is the case #1990 was filed from. #1912's body names no commit at
        # all, so a sha-only check reads it OPEN and hands out solved work again
        # — while CHG-1912-golden-anchor-merge-candidate.md sits on main,
        # describing exactly the fix. Without this probe the check would have
        # missed the very instance that motivated it.
        record = _landed_change_record(repo, full, issue)
        if record is not None:
            return Verdict("LANDED",
                           f"issue #{issue} has change record {record} on {ref}",
                           landed_as=record)
        return Verdict("OPEN", "the issue names no fixing commit, and no change record for it is on the line")

    # Only consider shas that resolve in this clone; prose and colour codes fall out.
    resolvable = [s for s in claimed
                  if _git(repo, "rev-parse", "--verify", "--quiet",
                          f"{s}^{{commit}}").returncode == 0]
    if not resolvable:
        return Verdict("UNKNOWN",
                       f"issue #{issue} cites {', '.join(claimed)} but none resolve in this clone")

    landed: list[str] = []
    needs_patch: list[str] = []
    for sha in resolvable:
        if _git(repo, "merge-base", "--is-ancestor", f"{sha}^{{commit}}", full).returncode == 0:
            landed.append(sha)
        else:
            needs_patch.append(sha)

    index: dict[str, str] = {}
    if needs_patch:
        index = _patch_index(repo, full)
        for sha in needs_patch:
            pid = _patch_id(repo, sha)
            # Same discipline as verify-fix-sha.sh: a rebased or squashed cite is
            # not a failure when its PATCH is on the line.
            if pid and pid in index:
                landed.append(sha)

    if landed:
        short = landed[0][:10]
        where = ""
        as_sha = index.get(_patch_id(repo, landed[0]), "") if landed else ""
        if as_sha and as_sha != landed[0]:
            where = f" (patch landed as {as_sha[:10]})"
        return Verdict("LANDED",
                       f"issue #{issue} cites fix {short}{where}, which is on {ref}",
                       landed_as=landed[0])

    return Verdict("OPEN",
                   f"issue #{issue} cites {', '.join(s[:10] for s in resolvable)}, "
                   f"none of which is on {ref} (by sha or by patch)")