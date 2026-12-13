"""Adds owning-repo resolution and an in-flight gate to scripts/dispatch.py.

The fleet spans two checkouts of the same remote (/Users/Scott/PSP-latro-1 and
~/projects/psp-latro). Every git question the dispatcher asked was answered
against ONE assumed root, so a branch that lives in the other checkout read as
unknown, and `rev-list --count` against a ref the local repo does not have
returns empty -- which looks identical to "0 commits ahead".

That produced two classes of wrong answer:

  1. #2046 was re-dispatched after it had already been done and merged. The
     issue list came from a cache taken before the merge.
  2. Branches holding unmerged work were reported as clean and were nearly
     deleted.

This module adds the missing facts: which repo owns a worktree, whether its
branch is ahead of main, and whether its tree is dirty.
"""

import json
import os
import subprocess

BRANCH_REF = "github/main"


def _git(args, cwd, timeout=60):
    try:
        r = subprocess.run(
            ["git"] + args, capture_output=True, text=True, cwd=cwd, timeout=timeout
        )
        return r.returncode, r.stdout.strip(), r.stderr.strip()
    except (subprocess.SubprocessError, OSError):
        return 1, "", "git failed"


def _cmd(argv: list[str], cwd, timeout: int = 90) -> tuple[int, str, str]:
    """Run an arbitrary command. `gh` is not git, so it cannot go through _git().

    Every question in this module used to be a git question, which is why
    _git() hardcodes the `git` prefix. #2174 needs `gh pr list`, and routing it
    through _git() produced a gate that failed CLOSED forever -- every branch
    read as undelivered, so the bug it fixes was never actually fixed. That is
    the safe direction to break in, and still a fix that does not fix.
    """
    try:
        r = subprocess.run(argv, capture_output=True, text=True, cwd=cwd, timeout=timeout)
        return r.returncode, r.stdout.strip(), r.stderr.strip()
    except (subprocess.SubprocessError, OSError) as exc:
        return 127, "", str(exc)


def owning_repo(cwd: str) -> str | None:
    """The checkout that actually contains `cwd`.

    Resolved from the worktree's own git metadata rather than from a configured
    root, because the fleet spans several checkouts and they do not agree.
    """
    if not cwd or not os.path.isdir(os.path.expanduser(cwd)):
        return None
    rc, common, _ = _git(
        ["rev-parse", "--path-format=absolute", "--git-common-dir"], cwd
    )
    if rc != 0 or not common:
        return None
    # `--git-common-dir` is the checkout root's .git for BOTH a main checkout and
    # a linked worktree, so no /worktrees/ stripping is needed here. An earlier
    # version stripped it defensively; a mutation showed the strip changed
    # nothing on a real linked worktree, because it is `--git-dir` (not
    # `--git-common-dir`) that carries the /worktrees/<name> suffix.
    if common.endswith("/.git"):
        return common[: -len("/.git")]
    return common


def branch_of(cwd: str) -> str | None:
    rc, out, _ = _git(["rev-parse", "--abbrev-ref", "HEAD"], cwd)
    if rc != 0 or not out or out == "HEAD":
        return None
    return out


def dirty_count(cwd: str) -> int:
    rc, out, _ = _git(["status", "--porcelain"], cwd)
    if rc != 0:
        return 0
    return len([ln for ln in out.splitlines() if ln.strip()])


def unmerged_count(cwd: str, branch_ref: str = BRANCH_REF) -> int | None:
    """Commits on this branch that `branch_ref` lacks.

    Returns None -- meaning UNKNOWN, never "0" -- when the owning repo cannot
    answer. `rev-list` against a ref the repo does not have exits non-zero with
    empty stdout, which a naive parser reads as zero unmerged commits: the exact
    inversion that hid real in-flight work.
    """
    repo = owning_repo(cwd)
    if not repo:
        return None
    branch = branch_of(cwd)
    if not branch:
        return None
    rc, _, _ = _git(["rev-parse", "--verify", branch_ref], repo)
    if rc != 0:
        return None
    rc, out, _ = _git(["rev-list", "--count", f"{branch_ref}..{branch}"], repo)
    if rc != 0 or not out.strip().isdigit():
        return None
    return int(out.strip())


def merged_prs_for(branch: str, cwd: str | None = None) -> tuple[list[dict], str]:
    """Merged PRs whose head branch is exactly `branch`.

    Returns ([pr, ...], why). `why` is non-empty whenever the list is empty,
    so a caller that finds nothing can say WHY -- an unreadable answer and a
    real "no PR" must not look alike, because one of them is a gate that failed
    and the other is the gate working.
    """
    rc, out, err = _cmd(
        ["gh", "pr", "list", "--head", branch, "--state", "merged",
         "--json", "number,mergeCommit,baseRefName,mergedAt,headRefOid"],
        cwd,
    )
    if rc != 0:
        return [], f"gh pr list failed for head {branch}: {(err or 'gh failed').strip()}"
    try:
        rows = json.loads(out or "[]")
    except ValueError:
        return [], f"gh returned unreadable JSON for head {branch}"
    if not isinstance(rows, list):
        return [], f"gh returned an unexpected shape for head {branch}"
    return [r for r in rows if isinstance(r, dict)], ""


def delivered_by_mainline(cwd: str, branch_ref: str = BRANCH_REF) -> tuple[bool, str]:
    """Has this worktree's branch already been delivered to the integration line?

    #2174: `in_flight()` asked only "does the branch have commits `branch_ref`
    lacks", so a branch whose work had been merged read as busy forever and its
    agent was excluded from all new work, permanently. On 2026-10-05 that held
    9 of 10 agents out while 13 issues sat free.

    DELIVERY IS THE PR'S WORD, NOT THE BRANCH'S SHAs
    --------------------------------------------------------
    The obvious check -- match the branch's commits against the line by
    patch-id, the way `verify-fix-sha.sh` matches a cited sha -- is measurably
    wrong on this repo's own instances of the bug (#2109 via PR #2145, #2121 via
    PR #2137). Both were delivered, and both still fail every content identity:

      * `docs/STATUS.md` is GENERATED. `make status` rewrites the build number
        and issue counts, so the branch's blob and the merged blob differ by
        construction. #2121's two diffs are the same patch in 360 vs 362 lines,
        differing only in `v3339`/`v3344` and the open-issue count.
      * A squash collapses N commits into 1, destroying per-commit identity.
      * The branches are stale. `INDEX.md` and `tests/unit/Makefile` are touched
        by nearly every commit, so the branch's exact intermediate blob is
        nowhere in main's history -- though main carries the same content plus
        later edits.

    Meanwhile a merged PR is authoritative and survives every one of those: a
    squash, a rebase and a fast-forward all produce a MERGED PR whose merge
    commit is an ancestor of the line. So the question asked here is "did a PR
    deliver THIS branch", and the test that the delivery actually landed is
    `merge-base --is-ancestor <mergeCommit> <branch_ref>` -- never the presence
    of the PR alone, because an unmerged or reverted one proves nothing.

    FAIL CLOSED. An unreadable repo, an absent ref, or a `gh` failure all return
    (False, why): the guard's whole job is to keep unfinished work from being
    dispatched over, and a tree nobody could read is not free capacity. `why`
    names the failure so the report says which one it was.
    """
    repo = owning_repo(cwd)
    if not repo:
        return False, "owning repo unreadable"
    branch = branch_of(cwd)
    if not branch:
        return False, "no branch checked out (detached HEAD?)"

    rc, _, _ = _git(["rev-parse", "--verify", branch_ref], repo)
    if rc != 0:
        return False, f"cannot resolve {branch_ref} -- fetch it first"

    ahead = unmerged_count(cwd, branch_ref)
    if ahead is None:
        return False, f"could not count commits {branch_ref} lacks"
    if ahead == 0:
        return True, f"no commits {branch_ref} lacks"

    prs, why = merged_prs_for(branch, repo)
    if why:
        return False, why

    for pr in prs:
        merge_oid = (pr.get("mergeCommit") or {}).get("oid")
        number = pr.get("number")
        if not merge_oid:
            # A merge with no commit (a rebase-and-drop, or a closed-and-reopened
            # record) proves nothing about this line.
            continue
        rc, _, _ = _git(["merge-base", "--is-ancestor", merge_oid, branch_ref], repo)
        if rc != 0:
            continue
        return True, (
            f"PR #{number} merged this branch; its merge commit {merge_oid[:10]} "
            f"is on {branch_ref}"
        )

    return False, (
        f"no merged PR has delivered {branch} to {branch_ref} "
        f"({ahead} commit(s) {branch_ref} still lacks)"
    )


def in_flight(cwd: str, branch_ref: str = BRANCH_REF) -> dict:
    """Everything needed to decide whether this worktree may be dispatched."""
    repo = owning_repo(cwd)
    branch = branch_of(cwd)
    dirty = dirty_count(cwd) if repo else 0
    ahead = unmerged_count(cwd, branch_ref) if repo else None
    return {
        "repo": repo,
        "branch": branch,
        "dirty": dirty,
        "unmerged": ahead,
        # UNKNOWN is not clean. Treating an unanswerable repo as safe is how
        # work gets dispatched into a tree whose state nobody has read.
        "unknown": ahead is None,
        "in_flight": bool(dirty) or (ahead or 0) > 0,
    }


def in_flight_or_none(cwd: str, branch_ref: str = BRANCH_REF) -> dict | None:
    """`in_flight`, or None when the caller gave us no worktree to judge.

    A dispatch plan built from a stubbed `herdr agent list` (as the controls in
    tests/unit/ do) carries no `cwd` at all. That is not an unreadable repo --
    it is no repo being asked about. Reporting UNKNOWN there makes every
    agent unskippable-but-unusable and silently empties the proposal list:
    #1965 stopped being dispatched on a branch carrying only this change, with
    no error anywhere. So an absent cwd yields "nothing to judge" (None) and the
    caller proceeds; an UNREADABLE cwd still yields `unknown` and is held back.
    """
    if not cwd or not str(cwd).strip():
        return None
    return in_flight(cwd, branch_ref)


def audit_fleet(fleet: list[dict], branch_ref: str = BRANCH_REF) -> list[dict]:
    """Annotate each agent dict with its owning repo and in-flight facts."""
    out = []
    for a in fleet:
        facts = in_flight(a.get("cwd", ""), branch_ref)
        out.append({**a, **facts})
    return out


if __name__ == "__main__":  # pragma: no cover - manual inspection aid
    p = subprocess.run(
        ["herdr", "agent", "list"], capture_output=True, text=True, timeout=60
    )
    try:
        rows = json.loads(p.stdout).get("result", {}).get("agents", [])
    except ValueError:
        rows = []
    fleet = [
        {
            "name": a.get("name"),
            "cwd": a.get("foreground_cwd") or a.get("cwd") or "",
            "status": a.get("agent_status"),
        }
        for a in rows
        if a.get("name")
    ]
    for row in audit_fleet(fleet):
        print(
            f"{row['name']:8} {row['status']:8} "
            f"repo={str(row['repo']).split('/')[-1]:24} "
            f"branch={str(row['branch']):32} "
            f"unmerged={row['unmerged']} dirty={row['dirty']} "
            f"{'IN-FLIGHT' if row['in_flight'] else ('UNKNOWN' if row['unknown'] else 'clean')}"
        )