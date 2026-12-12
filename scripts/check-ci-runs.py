#!/usr/bin/env python3
"""check-ci-runs.sh — did CI actually run for this PR? (#1966)

WHY THIS EXISTS
#1966 recorded a push that produced **no Actions run at all**: `gh pr checks`
reported "no checks reported", and `actions/runs?branch=…` returned
`total_count: 0` — not queued, not pending, no run object. The next push to the
same branch ran normally. The four causes that were *not* it (the workflow file,
a queue backlog, a bad head, the PR itself) were all ruled out from evidence, and
the remaining candidates are GitHub-side, so the honest answer was "unexplained".

What was still missing is the half that keeps happening: **a way to notice.**
Nothing in the repository treated "no run" as different from "a red run". At a
glance the PR checks UI shows the same nothing either way, which is how the repo
spent ten days reading a real gate defect as an external excuse (#1532 → #1961),
and how a silently-skipped run on a PR that edits `.github/workflows/` removes the
check exactly when it is most worth having.

So this makes absence a first-class verdict. It asks the API directly rather than
reading the checks UI, and it distinguishes five states that a badge cannot:

    RAN PASS     runs exist for this head sha and all concluded successfully
    RAN FAIL     runs exist and at least one concluded failure/cancelled/timed out
    PENDING      runs exist but none has concluded yet — genuinely still running
    NO RUNS      **no run object exists for this sha at all** — the #1966 case
    UNKNOWN      could not determine (no gh, not authed, API error, bad usage)

`NO RUNS` is the whole point: it is the one state that looks identical to
"still red" and carries no evidence at all. It exits non-zero *and* says what to
do about it, because a shrug is what this exists to end.

WHAT IT DELIBERATELY DOES NOT DO
It does not attribute a cause. #1966's evidence does not separate a GitHub-side
skip (minute threshold, transient scheduling, a race on a new branch) from a
configuration problem, and guessing would recreate the exact error #1532 made —
asserting a cause for a run that never happened, from a log that does not exist.
This reports the observation and the four ruled-out causes; the cause stays open
until an API page or a billing page says so.

It also does not gate anything. CI does not gate `main` (no `push` trigger —
still true, and a runner-minutes decision rather than a defect), so this is a
notice, not a merge requirement.

USAGE
    bash scripts/check-ci-runs.sh [--repo <owner/name>] [--branch <branch>]
    bash scripts/check-ci-runs.sh [--pr <number>]

    --expect disabled|enabled|any
                assert the repository's Actions STATE instead of inspecting runs.
                With Actions off by decision (#2577) a PR's zero checks is the
                expected state, and NO RUNS is not a symptom of anything.

    --pr N      resolve the branch and head sha from PR N
    --branch B  the branch to inspect (default: the current branch)
    --repo R    the repository (default: read from the `github` remote, then `origin`)

EXIT CODES — a caller can tell every state apart, which is the point:
    0  RAN PASS   runs exist, all successful
    1  RAN FAIL   runs exist, at least one did not succeed
    2  USAGE      bad arguments
    3  UNKNOWN    could not determine — nothing was judged
    4  NO RUNS    no run object exists for this head sha (#1966)

`PENDING` also exits 0: a run that has not finished yet is not a finding, and a
check that went red on every push in the minute before its verdict arrived would
teach people to ignore it.
"""

import argparse
import json
import re
import subprocess
import sys

# Exit codes, named so the selftest asserts on meaning rather than on integers.
EXIT_PASS = 0
EXIT_FAIL = 1
EXIT_USAGE = 2
EXIT_UNKNOWN = 3
EXIT_NO_RUNS = 4

# A conclusion that is not a success. `cancelled` and `skipped` are listed because a
# run whose only job was skipped has verified nothing, which is the #1966 failure
# mode wearing a different hat.
BAD_CONCLUSIONS = {
    "failure",
    "cancelled",
    "timed_out",
    "action_required",
    "startup_failure",
    # A whole run that concluded `skipped` never executed a step, so it verified
    # nothing. This is #1966's failure mode wearing a different hat: no logs, no
    # verdict, and a green-ish badge. (A skipped STEP inside a completed run is a
    # different thing and does not land here — the run's own conclusion is what
    # this set reads.)
    "skipped",
}


def run_gh(args):
    """Run gh and return (rc, stdout, stderr). Never raises."""
    try:
        p = subprocess.run(
            ["gh"] + args, capture_output=True, text=True, timeout=60
        )
    except FileNotFoundError:
        return 127, "", "gh not found on PATH"
    except subprocess.TimeoutExpired:
        return 124, "", "gh timed out"
    return p.returncode, p.stdout, p.stderr


def default_repo():
    """Resolve the repository from the checkout's remotes, by URL.

    The remote is picked by name (`github`, then `origin`) but the repository is
    read out of its URL, so a differently-named remote still yields the right
    owner/name. Returns None when nothing can be determined.
    """
    for remote in ("github", "origin"):
        try:
            p = subprocess.run(
                ["git", "remote", "get-url", remote],
                capture_output=True,
                text=True,
                timeout=30,
            )
        except (FileNotFoundError, subprocess.TimeoutExpired):
            continue
        if p.returncode != 0:
            continue
        m = re.search(r"github\.com[:/]([^/]+/[^/\s]+?)(?:\.git)?\s*$", p.stdout.strip())
        if m:
            return m.group(1)
    return None


def actions_permissions(repo):
    """Is Actions enabled for this repository? (True | False | None, reason).

    `repos/<o>/<r>/actions/permissions` is the state, not the symptom: a disabled
    repository creates no run objects, so every branch reports `NO RUNS` and the
    checks UI shows nothing. Asked here so a caller can say WHICH of those two
    worlds it is looking at (#2577, #2589).
    """
    rc, out, err = run_gh(["api", f"repos/{repo}/actions/permissions"])
    if rc != 0:
        return None, (err.strip() or f"gh api exited {rc}")
    try:
        doc = json.loads(out)
    except (ValueError, TypeError):
        return None, "unreadable JSON from actions/permissions"
    if "enabled" not in doc:
        return None, "actions/permissions returned no 'enabled' field"
    return bool(doc["enabled"]), None


def resolve_pr(repo, number):
    """Return (branch, head_sha) for a PR number, or (None, error)."""
    rc, out, err = run_gh(
        [
            "api",
            f"repos/{repo}/pulls/{number}",
            "--jq",
            "[.head.ref, .head.sha] | @tsv",
        ]
    )
    if rc != 0:
        return None, err.strip() or f"gh api failed (rc {rc})"
    parts = out.strip().split("\t")
    if len(parts) != 2 or not parts[0] or not parts[1]:
        return None, f"unexpected response: {out.strip()[:120]!r}"
    return (parts[0], parts[1]), None


def current_branch():
    try:
        p = subprocess.run(
            ["git", "branch", "--show-current"],
            capture_output=True,
            text=True,
            timeout=30,
        )
    except (FileNotFoundError, subprocess.TimeoutExpired):
        return None
    name = p.stdout.strip()
    return name or None


def fetch_runs(repo, branch):
    """Return (runs, error). `runs` is a list of workflow-run dicts.

    Queried by branch, then filtered to the head sha by the caller: the API's branch
    filter has been observed to miss runs, so the sha is the authority.
    """
    rc, out, err = run_gh(
        [
            "api",
            f"repos/{repo}/actions/runs?branch={branch}&per_page=50",
            "--jq",
            "[.total_count, (.workflow_runs | length)] | @tsv",
        ]
    )
    if rc != 0:
        return None, err.strip() or f"gh api failed (rc {rc})"

    rc, out, err = run_gh(
        [
            "api",
            f"repos/{repo}/actions/runs?branch={branch}&per_page=50",
            "--jq",
            ".workflow_runs[] | [.id, .head_sha, .status, (.conclusion // \"\"), .event, .html_url] | @tsv",
        ]
    )
    if rc != 0:
        return None, err.strip() or f"gh api failed (rc {rc})"

    runs = []
    for line in out.splitlines():
        if not line.strip():
            continue
        parts = line.split("\t")
        if len(parts) < 5:
            continue
        runs.append(
            {
                "id": parts[0],
                "head_sha": parts[1],
                "status": parts[2],
                "conclusion": parts[3],
                "event": parts[4],
                "url": parts[5] if len(parts) > 5 else "",
            }
        )
    return runs, None


def classify(runs, head_sha):
    """Return (verdict, runs_for_sha). The whole classification, in one place."""
    mine = [r for r in runs if r["head_sha"] == head_sha]
    if not mine:
        return "NO RUNS", []
    if any(r["status"] != "completed" for r in mine):
        # Some ran, none finished. If any finished badly, that is a failure now,
        # not a wait — a red run should never be reported as "still running".
        if any(r["conclusion"] in BAD_CONCLUSIONS for r in mine):
            return "RAN FAIL", mine
        return "PENDING", mine
    if any(r["conclusion"] in BAD_CONCLUSIONS for r in mine):
        return "RAN FAIL", mine
    return "RAN PASS", mine


def main(argv):
    ap = argparse.ArgumentParser(add_help=True, description=__doc__)
    ap.add_argument("--repo")
    ap.add_argument("--branch")
    ap.add_argument("--pr", type=int)
    ap.add_argument(
        "--expect",
        choices=("any", "enabled", "disabled"),
        default="any",
        help="assert the repository's Actions state instead of inspecting runs; "
             "'disabled' is the #2577 decision, and a PR's zero checks is then expected",
    )
    args = ap.parse_args(argv[1:])

    repo = args.repo or default_repo()
    if not repo:
        print("check-ci-runs: UNKNOWN — no repository could be resolved", file=sys.stderr)
        print("  pass --repo <owner/name>, or run inside a checkout with a github/origin remote.")
        return EXIT_UNKNOWN

    # The state, before any run: with Actions disabled there are never run objects
    # to inspect, so asking "did a run happen" misreads the world as `NO RUNS`.
    if args.expect != "any":
        enabled, why = actions_permissions(repo)
        if enabled is None:
            print(f"check-ci-runs: UNKNOWN — actions/permissions unreadable: {why}",
                  file=sys.stderr)
            print("  nothing was judged; this needs `gh` and an authenticated token.")
            return EXIT_UNKNOWN
        found = "enabled" if enabled else "disabled"
        print(f"check-ci-runs: repo={repo} actions={found}")
        if found == args.expect:
            if found == "disabled":
                print("  ✅ DISABLED — Actions is off by decision (#2577).")
                print("     A PR showing zero checks is the EXPECTED state: not pending,")
                print("     not green, not red. The merge authority is the local gate.")
            else:
                print("  ✅ ENABLED — Actions is on, so runs are expected on every PR.")
            return EXIT_PASS
        if args.expect == "disabled":
            print(f"  ❌ EXPECTED disabled, found {found.upper()}.")
            print("     The corpus says Actions is off (#2577: ci.yml, AGENTS.md,")
            print("     WORKFLOWS). Either the decision changed and those documents are")
            print("     now wrong, or something re-enabled it. Fix whichever is untrue.")
        else:
            print(f"  ❌ EXPECTED enabled, found {found.upper()}.")
            print("     No run will ever appear for any PR; `NO RUNS` is not a wait.")
        return EXIT_FAIL

    branch = args.branch
    head_sha = None

    if args.pr:
        resolved, err = resolve_pr(repo, args.pr)
        if err:
            print(f"check-ci-runs: UNKNOWN — could not read PR #{args.pr}: {err}", file=sys.stderr)
            return EXIT_UNKNOWN
        branch, head_sha = resolved
    if not branch:
        branch = current_branch()
    if not branch:
        print("check-ci-runs: UNKNOWN — detached HEAD and no --branch/--pr given", file=sys.stderr)
        return EXIT_UNKNOWN

    # The branch's tip as this checkout sees it. When a PR number was given, the
    # PR's own head sha wins; otherwise the local tip is the best guess available.
    if head_sha is None:
        try:
            p = subprocess.run(
                ["git", "rev-parse", "HEAD"], capture_output=True, text=True, timeout=30
            )
            head_sha = p.stdout.strip() if p.returncode == 0 else None
        except (FileNotFoundError, subprocess.TimeoutExpired):
            head_sha = None

    runs, err = fetch_runs(repo, branch)
    if err:
        print(f"check-ci-runs: UNKNOWN — could not list runs for {branch}: {err}", file=sys.stderr)
        return EXIT_UNKNOWN
    if runs is None:
        # fetch_runs signals "could not determine" only through err; this is a
        # belt-and-braces guard so a future edit cannot turn None into a crash.
        print(f"check-ci-runs: UNKNOWN — no run list for {branch}", file=sys.stderr)
        return EXIT_UNKNOWN

    print(f"check-ci-runs: repo={repo} branch={branch} head={(head_sha or '<unknown>')[:8]}")

    if not head_sha:
        print("  ⚠️  head sha could not be resolved, so runs are reported unfiltered:")
        for r in runs[:10]:
            print(f"     run {r['id']}  {r['status']}/{r['conclusion'] or '-'}  {r['head_sha'][:8]}  {r['event']}")
        print("  UNKNOWN — pass --pr <n> to judge a specific head.")
        return EXIT_UNKNOWN

    verdict, mine = classify(runs, head_sha)

    if verdict == "RAN PASS":
        print(f"  ✅ RAN PASS — {len(mine)} run(s), all successful:")
        for r in mine:
            print(f"     run {r['id']}  {r['event']}  {r['url']}")
        return EXIT_PASS

    if verdict == "RAN FAIL":
        print(f"  ❌ RAN FAIL — {len(mine)} run(s), at least one did not succeed:")
        for r in mine:
            mark = "❌" if r["conclusion"] in BAD_CONCLUSIONS else "…"
            print(f"     {mark} run {r['id']}  {r['status']}/{r['conclusion'] or '-'}  {r['url']}")
        print("  This is a real verdict: read the log before explaining it away (#1956).")
        return EXIT_FAIL

    if verdict == "PENDING":
        print(f"  ⏳ PENDING — {len(mine)} run(s) exist for this sha, none has concluded:")
        for r in mine:
            print(f"     … run {r['id']}  {r['status']}  {r['url']}")
        print("  Not a finding — a run object exists, so this is a wait and not an absence.")
        print("  Re-check in a few minutes; if the run never appears, that is a different verdict.")
        return EXIT_PASS

    # NO RUNS — the #1966 case, and the reason this script exists.
    print(f"  ⚠️  NO RUNS — no Actions run object exists for {head_sha[:8]} on '{branch}'.")
    print("")
    print("  This is NOT 'still red'. A red run executed and has a log; this has produced")
    print("  no evidence at all, and the PR checks UI cannot tell you which you have.")
    print("")
    print("  Already ruled out for #1966 (do not re-derive these):")
    print("    · the workflow file — ci.yml active, parses, both jobs fetch-depth: 0")
    print("    · a queue backlog — nothing repo-wide was queued or in_progress")
    print("    · a bad head — the sha was on the remote and a non-Actions suite existed")
    print("    · the PR — the same PR ran normally on the next push")
    print("")
    print("  Do this next, in order:")
    print("    1. re-run now and in ~5 min — a run can appear late rather than never")
    print(f"       gh run list --repo {repo} --branch {branch}")
    print("    2. look for the sha anywhere, in case it was attributed elsewhere")
    print(f"       gh api repos/{repo}/actions/runs?event=pull_request --jq \\")
    print("         '.workflow_runs[] | select(.head_sha==\\\"%s\\\") | .html_url'" % head_sha)
    print("    3. check the repository's Actions usage/billing page NOW — this is the")
    print("       evidence #1532 lacked, and it would confirm or kill the minute-threshold theory")
    print("    4. re-run the workflow on the PR. If it passes on demand, the original")
    print("       absence was environmental and needs no new push.")
    print("")
    print("  Do NOT attribute a cause from this output. The evidence above does not separate")
    print("  a GitHub-side skip from a configuration problem, and guessing is the error #1532")
    print("  made — a cause asserted for a run that never happened, from a log that does not exist.")
    return EXIT_NO_RUNS


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv))
    except KeyboardInterrupt:
        sys.exit(EXIT_UNKNOWN)