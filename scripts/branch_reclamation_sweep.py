#!/usr/bin/env python3
"""branch_reclamation_sweep.py — classify local branches that hold commits on no remote (#2095).

WHY THIS EXISTS
    `make pre-merge-check` (retired in #2573) used to print a count of branches
    with unmerged commits and did not fail on it, so 100+ commits sitting in
    disposable worktrees were invisible. The raw count is also a poor risk
    number: a squash-merged PR leaves its branch behind holding commits that ARE
    on main under a different sha, which reads identically to an abandoned
    branch. This separates them.

HOW A BRANCH IS MEASURED
    `git rev-list --count <branch> --not --remotes=github`
        "does this branch hold commits no remote has". Deliberately not
        `git ls-remote`, which asks whether a ref exists and answers empty
        identically for an unpushed branch and a nonexistent one.

HOW IT IS CLASSIFIED
    `git cherry github/main <branch>` is the discriminator. It matches by
    patch-id, so a rebase or squash cannot hide an equivalent change:

        - (minus)  an equivalent patch is ALREADY on main   -> LANDED
        + (plus)   the commit is NOT on main               -> AT RISK

    Every commit on the branch being a minus is the false-positive class this
    issue is mostly about; a single plus is real work.

    `cherry` only ever runs over commits the branch holds that main does not,
    so `pushed` below is measured the same way for every row and is
    self-consistent with the classification.

FAIL-OPEN AND FAIL-CLOSED, DELIBERATELY
    A branch that cannot be measured is reported as UNKNOWN, never as landed
    and never as safe. An unreadable input must not read as "already on main"
    (#2002's lesson), and a worktree fleet must not prune on a guess.

USAGE
    branch_reclamation_sweep.py [--json] [--remote github] [--main-ref <ref>]

    The integration ref is resolved by scripts/lib/mainline.sh (#2462) — full
    refname, never a short name a local branch can shadow. `--main-ref` names one
    explicitly; `--remote` selects which remote's refs count as "pushed".
"""

import argparse
import json
import re
import os
import subprocess
import sys
import concurrent.futures

LANDED = "landed"
AT_RISK = "at-risk"
RESIDUE = "residue"
UNKNOWN = "unknown"

TICK, CROSS = "+", "-"

# #2355: the per-branch range-diff is the slow step (~1s each; ~350 branches on
# this repo). It is CPU/IO bound and independent per branch, so a bounded pool
# cuts the wall clock. Capped low: past a handful the git processes contend for
# the same object store and the win flattens. PSP_LATRO_SWEEP_WORKERS overrides.
WORKER_CAP = 8


def default_workers():
    """Worker count for parallel classification, or 1 to force the serial path."""
    override = os.environ.get("PSP_LATRO_SWEEP_WORKERS")
    if override is not None:
        try:
            n = int(override)
        except ValueError:
            n = 0
        if n >= 1:
            return n
    return max(1, min(os.cpu_count() or 1, WORKER_CAP))


def git(*args, cwd=None):
    return subprocess.run(
        ["git", *args], capture_output=True, text=True, cwd=cwd
    )


def out(*args):
    return git(*args).stdout.strip()


def branches():
    return [
        b.strip()
        for b in out("for-each-ref", "--format=%(refname:short)", "refs/heads/").splitlines()
        if b.strip()
    ]


def not_merged(branch, main_ref):
    """Local branches main does not already contain."""
    if git("merge-base", "--is-ancestor", branch, main_ref).returncode != 0:
        return True
    return False


def unpushed_count(branch, remote):
    raw = out("rev-list", "--count", branch, "--not", f"--remotes={remote}")
    return int(raw) if raw.isdigit() else 0


def classify(branch, main_ref):
    r"""Return (counts, reason). counts maps 'minus'/'plus' -> int.

    WHAT THE BRANCH PRODUCED, asked by name.

    `git cherry <main> <branch>` matches commits by patch-id. Right for a rebase,
    wrong for a squash: a squash rewrites the diff, so the patch-id differs and the
    commit reads \`+\` (not landed) even when the resulting files are byte-identical
    on main. That is the defect #2213 documented; on fix/2138-joker-parity it
    reported two commits as unmerged while test_joker_parity_2138.c and
    joker_effect_table.c were IDENTICAL blobs on main.

    So: \`git range-diff <base> <branch> <main>\` lays the branch's patches against
    main's since the shared base, marking each pairing:

        \`=\`   identical on both sides          -> landed
        \`!\`   rewritten (a squash always is)   -> landed, the content arrived
        \`<\`   branch-side only                -> genuinely unlanded
        \`-:\`  main-side only                  -> main's later work, not ours

    Only the third is at risk. Comparing file hunks instead would call a squash
    unlanded, since a squash applies the same content from a different base and
    so produces a different patch.

    Note this reports a MIXED branch as at risk: a branch holding one landed fix
    and one unlanded follow-up gets \`plus >= 1\`. That is deliberate — the branch
    does hold content main has never seen, which is the number this sweep exists
    to report.
    """
    base = git("merge-base", main_ref, branch)
    if base.returncode != 0:
        return None, f"merge-base failed: {base.stderr.strip()[:120]}"
    rd = git("range-diff", base.stdout.strip(), branch, main_ref)
    if rd.returncode != 0:
        return None, f"git range-diff failed: {rd.stderr.strip()[:120]}"

    tally = {"minus": 0, "plus": 0}
    header = re.compile(
        r"^[ ]*(\d+|-):[ ]+(?:[0-9a-f]{7,40}|-{5,})[ ]+([=!<])[ ]+"
        r"(\d+|-):[ ]+([0-9a-f]{7,40}|-{5,})[ ]+"
    )
    for line in rd.stdout.splitlines():
        m = header.match(line)
        if not m or m.group(1) == "-":
            continue  # not a pairing line, or main-side only
        if m.group(4).startswith("-"):
            tally["plus"] += 1  # left-only: unlanded
        else:
            tally["minus"] += 1
    if tally["minus"] + tally["plus"] == 0:
        return None, "range-diff matched no patch from this branch"
    return tally, ""


def classify_many(branches, main_ref, workers=None):
    """classify() every branch, preserving input order.

    Each classify() shells out to git for READS only (merge-base, range-diff),
    so a bounded pool runs them concurrently without touching the index or any
    lock. `ThreadPoolExecutor.map` yields results in submission order, so the
    verdict sequence is identical to the serial `for b in branches` loop no
    matter which branch finishes first. That ordering is part of the contract:
    the gate prints the classifier's rows in order, so a completion-ordered
    implementation (as_completed) would reorder its output and this is the
    reason it is not used (#2355).

    workers <= 1 (or one branch) takes the serial path, which also keeps the
    workers=1 self-test honest: it exercises the same code the pool wraps.
    """
    branches = list(branches)
    if workers is None:
        workers = default_workers()
    if workers <= 1 or len(branches) <= 1:
        return [classify(b, main_ref) for b in branches]
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
        return list(pool.map(lambda b: classify(b, main_ref), branches))


def _mainline_record(*args):
    """(state, name, full, source, reason) from scripts/lib/mainline.sh (#2462).

    The sweep used to hand `github/main` (or `origin/main`) straight to
    `git merge-base` / `git range-diff`. With refs/heads/github/main present git
    prefers the local branch, so a reclaim sweep could classify every branch
    against a commit that is not the integration line — the #1470 defect, in the
    path whose job is deciding what is safe to prune.
    """
    lib = os.path.join(os.path.dirname(os.path.abspath(__file__)), "lib", "mainline.sh")
    proc = subprocess.run(["bash", lib] + list(args), cwd=os.getcwd(),
                          capture_output=True, text=True)
    fields = (proc.stdout.rstrip("\n").split("\t") + [""] * 5)[:5]
    return tuple(fields)


def integration_ref(main_ref=None) -> tuple[str | None, str]:
    """(remote, full integration ref) for this checkout, asked of the one owner.

    A shadowed name is a refusal, not a fallback: every verdict below is computed
    through this ref. A missing one is UNKNOWN, never "nothing to prune".
    """
    if main_ref:
        state, name, full, _source, reason = _mainline_record("resolve", main_ref)
    else:
        state, name, full, _source, reason = _mainline_record("integration")
    if state == "SHADOWED":
        raise SystemExit("refusing to sweep against a shadowed mainline: %s" % reason)
    if state != "OK" or not full:
        raise SystemExit(reason or "no integration ref resolves in this checkout")
    remote = name.split("/", 1)[0] if "/" in name else None
    return remote, full


def sweep(remote=None, main_ref=None):
    if remote is None or main_ref is None:
        resolved_remote, resolved_ref = integration_ref(main_ref)
        if remote is None:
            remote = resolved_remote or "github"
        main_ref = resolved_ref
    rows = []
    candidates = []
    for b in branches():
        if not not_merged(b, main_ref):
            continue
        pushed_unpushed = unpushed_count(b, remote)
        if not pushed_unpushed:
            continue
        candidates.append((b, pushed_unpushed))
    # #2355: the slow range-diff step runs in a bounded pool; ordering is
    # preserved, so the rows below are the same as the serial loop produced.
    verdicts = classify_many([b for b, _ in candidates], main_ref)
    for (b, pushed_unpushed), (counts, reason) in zip(candidates, verdicts):
        if counts is None:
            verdict, why = UNKNOWN, reason
            at_risk = None
        elif counts["plus"] == 0:
            verdict, why, at_risk = LANDED, "every commit already on main by patch-id", 0
        else:
            verdict, why, at_risk = AT_RISK, "at least one commit is not on main", counts["plus"]
        rows.append(
            {
                "branch": b,
                "verdict": verdict,
                "commits_no_remote": pushed_unpushed,
                "at_risk_commits": at_risk,
                "already_on_main": counts["minus"] if counts else None,
                "note": why,
            }
        )
    rows.sort(key=lambda r: (-(r["at_risk_commits"] or 0), r["branch"]))
    return rows


def summarise(rows):
    by = {LANDED: 0, AT_RISK: 0, RESIDUE: 0, UNKNOWN: 0}
    risk_commits = 0
    for r in rows:
        by[r["verdict"]] += 1
        risk_commits += r["at_risk_commits"] or 0
    return {
        "branches_with_commits_no_remote": len(rows),
        "landed_false_positives": by[LANDED],
        "at_risk_branches": by[AT_RISK],
        "at_risk_commits": risk_commits,
        "unknown": by[UNKNOWN],
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--remote", default=None)
    ap.add_argument("--main-ref", default=None)
    a = ap.parse_args()

    try:
        rows = sweep(a.remote, a.main_ref)
    except SystemExit as exc:
        print("ERROR: %s" % exc, file=sys.stderr)
        return 2
    summary = summarise(rows)

    if a.json:
        print(json.dumps({"summary": summary, "rows": rows}, indent=2))
        return 0

    print(
        f"branches holding commits on no remote ({a.remote}): "
        f"{summary['branches_with_commits_no_remote']}"
    )
    print(f"  landed (false positives) : {summary['landed_false_positives']}")
    print(f"  at risk (branches)       : {summary['at_risk_branches']}")
    print(f"  at risk (commits)        : {summary['at_risk_commits']}")
    print(f"  unknown (unreadable)     : {summary['unknown']}")
    print()
    print(f"{'AT RISK':>7} {'NOBRM':>6}  branch")
    for r in rows:
        if r["verdict"] != AT_RISK:
            continue
        print(f"{r['at_risk_commits']:>7} {r['commits_no_remote']:>6}  {r['branch']}")
    if summary["unknown"]:
        print()
        print("UNKNOWN — not measured, do not prune:")
        for r in rows:
            if r["verdict"] == UNKNOWN:
                print(f"          {r['commits_no_remote']:>6}  {r['branch']}  ({r['note']})")
    return 0


if __name__ == "__main__":
    sys.exit(main())