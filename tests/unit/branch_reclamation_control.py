#!/usr/bin/env python3
"""Control for branch_reclamation_sweep.py (#2095).

A sweep that only ever says AT RISK would look identical to a correct one on
this repository, because most branches here really are at risk. So each arm is
proved against a branch whose correct answer is known in advance.

THE KNOWN ANSWERS
    pr-2086, pr-2078 — both are MERGED PRs. Each holds one commit on no remote
    whose equivalent patch IS on github/main, because squash-merge rewrote the
    content the sha names. Both must classify LANDED. If the sweep reported
    them at risk it would be re-issuing the false positive this issue exists to
    separate — 35 of the 61 rows on this repo are exactly that shape.

    control-live — a branch whose commit is genuinely NOT on main. It must
    classify AT RISK. Without this arm the LANDED checks could pass against a
    sweep that calls everything landed.

Both arms run in a throwaway --detach worktree at github/main with ONLY the
sweep and this control copied in. A control that inherits a build, a warm tree,
or the repo's own branch set proves nothing: the real repo has 179 branches and
would mask any stub.

The mutant arms re-run the same assertions against a deliberately broken
classifier, so "the control passes" is not the same claim as "the control bites".
"""

import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
SWEEP_SRC = os.path.join(REPO, "scripts", "branch_reclamation_sweep.py")

results = []


def check(name, ok, detail=""):
    results.append((name, ok, detail))
    print(("  ok   " if ok else "  FAIL ") + name + (f"  — {detail}" if detail and not ok else ""))


def run(args, cwd):
    return subprocess.run(args, capture_output=True, text=True, cwd=cwd)


class FixtureError(RuntimeError):
    """A fixture step failed. Named, so the control fails loudly (#2407)."""


def fixture_git(wt, *args, env=None):
    return subprocess.run(["git", "-C", wt, *args], capture_output=True,
                          text=True, env=env)


def fixture_step(r, step):
    """Assert a fixture step succeeded, naming it when it did not.

    The fixture build used to run `git checkout -b` and `git branch -f` and
    ignore their exit codes. `git branch -f` refuses to move a branch that is
    checked out — and every fixture branch was checked out in the very worktree
    being used to build it — so the landed fixture silently kept the base as its
    tip: `merge-base(main, ctl-landed)` collapsed to the base, `git range-diff`
    found no branch-side patch, the sweep skipped the branch as holding nothing
    on any remote, and arm 1 read a bare None. The same shape recurs on a repeat
    run, where a leftover branch name makes `checkout -b` fail. A fixture step
    that fails must fail the control and name itself, never corrupt quietly.
    """
    if r.returncode != 0:
        lines = (r.stderr or r.stdout or "").strip().splitlines()
        raise FixtureError(f"{step}: {lines[0][:200] if lines else 'no output'}")
    return r


def integration_remote(repo: str) -> str:
    """The remote whose main is the integration line, in THIS checkout.

    Same defect class as #2206, which fixed dispatch_already_landed_control's
    hardcoded `refs/remotes/github/main`: a fresh clone and every GitHub Actions
    checkout name their remote `origin`, so a hardcoded `github` cannot resolve and
    the control dies at `git worktree add <remote>/main`. Resolve by trying each
    candidate and taking the first that actually answers, rather than assuming a
    name.
    """
    for candidate in ("github", "origin"):
        r = run(["git", "-C", repo, "rev-parse", "--verify", f"{candidate}/main"], None)
        if r.returncode == 0:
            return candidate
    return None


def make_worktree(sweep_src, remote=None):
    """A detached worktree at the integration ref holding only the sweep."""
    if remote is None:
        remote = integration_remote(REPO)
        if remote is None:
            return None, "no integration ref: neither github/main nor origin/main resolves here"
    d = tempfile.mkdtemp(prefix="sweepctl-")
    wt = os.path.join(d, "wt")
    r = run(["git", "-C", REPO, "worktree", "add", "--detach", wt, f"{remote}/main"], None)
    if r.returncode != 0:
        return None, r.stderr
    os.makedirs(os.path.join(wt, "scripts", "lib"), exist_ok=True)
    shutil.copy(sweep_src, os.path.join(wt, "scripts", "branch_reclamation_sweep.py"))
    # #2462: the sweep asks scripts/lib/mainline.sh for the integration ref, so the
    # fixture carries the resolver too — a copy without it is not a copy of the tool.
    shutil.copy(os.path.join(REPO, "scripts", "lib", "mainline.sh"),
                os.path.join(wt, "scripts", "lib", "mainline.sh"))
    return wt, ""


def classify_in(wt, branch, sweep="scripts/branch_reclamation_sweep.py"):
    """Ask the sweep about exactly one branch, via a stubbed branch list."""
    stub = os.path.join(wt, "scripts", "_stub_branches.py")
    with open(stub, "w") as f:
        f.write(
            "import sys, runpy\n"
            f"sys.argv = ['sweep', '--json']\n"
            "import scripts.branch_reclamation_sweep as S\n" if False else
            "import sys\n"
            "sys.argv=['sweep','--json']\n"
            "import importlib.util, json\n"
            f"spec=importlib.util.spec_from_file_location('S', '{os.path.join(wt, 'scripts', 'branch_reclamation_sweep.py')}')\n"
            "S=importlib.util.module_from_spec(spec); spec.loader.exec_module(S)\n"
            f"S.branches = lambda: [{branch!r}]\n"
            "S.sweep()\n"
            "rows=S.sweep()\n"
            "print('RESULT'+json.dumps(rows))\n"
        )
    r = run([sys.executable, stub], wt)
    for line in r.stdout.splitlines():
        if line.startswith("RESULT"):
            return __import__("json").loads(line[6:])
    global STUB_LAST_ERR
    STUB_LAST_ERR = (r.stdout or "")[-300:] + " | " + (r.stderr or "")[-300:]
    return None


def verdict_for(rows, branch):
    for r in rows or []:
        if r["branch"] == branch:
            return r["verdict"], r
    return None, None


def fixture_branches(wt, created):
    """Build the fixtures inside the worktree, under per-run unique names.

    The arms used to name real branches (pr-2086, pr-2078,
    rescue/1479-sequence-goldens). That is a control that inherits a warm tree:
    the moment those branches move, are merged by ancestry, are deleted, or — as
    happened here — are pushed to a remote for archival, the premise changes and
    the arms stop measuring anything.

    Neither may the fixtures be built under FIXED names: `ctl-landed` and friends
    are repo-global refs in the caller's repository, and the fixture worktree is
    a worktree OF that repository. A run that died before cleanup left those refs
    behind, so the next run's `git checkout -b ctl-landed` failed — the branch was
    already there — and its ignored exit code pointed the arm at a stale sha. The
    names are therefore unique per run (pid + random token), and every fixture
    step is checked, so a collision or any other failure fails the control by
    name instead of silently measuring the wrong commit.

    Fixtures are built on a DETACHED HEAD and published with `git branch <name>
    <sha>`; no fixture branch is ever checked out. That matters: `git branch -f`
    refuses to move a checked-out branch, which is what silently left ctl-landed
    at the base — the defect this control exists to catch, in the control itself.

      landed   — a commit whose diff is byte-identical to one already on main, so
                 the patch-id matches and the range-diff pairs it (`=`), which is
                 the squash-merge shape this tool exists to detect.
      at-risk  — a commit with a diff that exists nowhere on main.
      multi    — three commits, so a mutant that answers a constant 1 is observable.

    `created` collects the names actually made, so main() can delete exactly the
    branches this run created even if a later step fails.
    """
    base = out_in(wt, "rev-parse", "HEAD")
    if not base:
        raise FixtureError("git rev-parse HEAD (fixture base): no output")
    token = f"{os.getpid()}-{os.urandom(4).hex()}"
    names = {
        "ctl-landed": f"ctl-landed-{token}",
        "ctl-at-risk": f"ctl-at-risk-{token}",
        "ctl-multi": f"ctl-multi-{token}",
    }
    env = dict(os.environ, GIT_AUTHOR_NAME="ctl", GIT_AUTHOR_EMAIL="ctl@x",
               GIT_AUTHOR_DATE="2026-01-01T00:00:00",
               GIT_COMMITTER_NAME="ctl", GIT_COMMITTER_EMAIL="ctl@x",
               GIT_COMMITTER_DATE="2026-01-01T00:00:00")
    made = {}

    # landed: a commit with the donor's TREE and PARENT but a different message.
    # Same diff, therefore the same patch-id, but a different sha — which is
    # precisely what a squash merge leaves behind: the branch holds a commit main
    # does not have ancestrally, whose patch IS on main. cherry-pick cannot build
    # this (the donor is an ancestor of HEAD, so the change is already there and
    # the pick is empty), and a raw `git apply` cannot be relied on to reproduce
    # the diff byte-exactly. A non-merge commit is required: `git show` on a merge
    # yields a combined diff `git apply` cannot reproduce, so the patch-id would
    # not match and the fixture would read AT RISK instead of LANDED.
    donor = out_in(wt, "rev-list", "--first-parent", "--no-merges",
                   "--max-count=1", base)
    parent = out_in(wt, "rev-parse", f"{donor}^")
    tree = out_in(wt, "rev-parse", f"{donor}^{{tree}}")
    cp = fixture_step(
        fixture_git(wt, "commit-tree", tree, "-p", parent,
                    "-m", "ctl: identical diff to a commit already on main", env=env),
        "git commit-tree (landed fixture)")
    fixture_step(
        fixture_git(wt, "branch", names["ctl-landed"], cp.stdout.strip()),
        f"git branch {names['ctl-landed']} (landed fixture)")
    created.append(names["ctl-landed"])
    made["ctl-landed"] = names["ctl-landed"]

    # at-risk: a new commit whose diff exists on no remote.
    fixture_step(fixture_git(wt, "checkout", "-q", "--detach", base),
                 "git checkout --detach (at-risk fixture)")
    with open(os.path.join(wt, "ctl-at-risk.txt"), "w") as f:
        f.write("a change that exists on no remote\n")
    fixture_step(fixture_git(wt, "add", "--", "ctl-at-risk.txt"),
                 "git add (at-risk fixture)")
    fixture_step(fixture_git(wt, "commit", "-q",
                             "-m", "ctl: a genuinely new commit", env=env),
                 "git commit (at-risk fixture)")
    fixture_step(fixture_git(wt, "branch", names["ctl-at-risk"], "HEAD"),
                 f"git branch {names['ctl-at-risk']} (at-risk fixture)")
    created.append(names["ctl-at-risk"])
    made["ctl-at-risk"] = names["ctl-at-risk"]

    # multi: several commits, so a mutant that reports a constant 1 is observable.
    # The M3 arm needs this: on a one-commit branch a constant-1 answer is
    # indistinguishable from the truth.
    fixture_step(fixture_git(wt, "checkout", "-q", "--detach", base),
                 "git checkout --detach (multi fixture)")
    for i in range(3):
        with open(os.path.join(wt, "ctl-multi.txt"), "a") as f:
            f.write(f"line {i}\n")
        fixture_step(fixture_git(wt, "add", "--", "ctl-multi.txt"),
                     f"git add (multi fixture commit {i})")
        fixture_step(fixture_git(wt, "commit", "-q",
                                 "-m", f"ctl: multi fixture commit {i}", env=env),
                     f"git commit (multi fixture commit {i})")
    fixture_step(fixture_git(wt, "branch", names["ctl-multi"], "HEAD"),
                 f"git branch {names['ctl-multi']} (multi fixture)")
    created.append(names["ctl-multi"])
    made["ctl-multi"] = names["ctl-multi"]

    fixture_step(fixture_git(wt, "checkout", "-q", "--detach", base),
                 "git checkout --detach (reset to base)")
    return made


def out_in(wt, *args):
    return subprocess.run(["git", "-C", wt, *args], capture_output=True,
                          text=True).stdout.strip()


def main():
    print("control: branch_reclamation_sweep.py (#2095)")

    # Names of the fixture refs this run actually created, so cleanup deletes
    # exactly those even if a later step raises. The refs are repo-global in the
    # caller's repository (os.path.dirname(REPO) of this file's repo, via the
    # worktree), so a leak poisons every later run — see the finally block.
    created = []
    wt, err = make_worktree(SWEEP_SRC)
    if not wt:
        print(f"  FAIL could not create control worktree: {err}")
        return 1
    try:
        try:
            fx = fixture_branches(wt, created)
        except FixtureError as exc:
            # A fixture that half-built is the defect being guarded against, so
            # it fails by name rather than letting the arms measure a stale sha.
            check("fixtures build (every fixture git step succeeds)", False, str(exc))
            fx = None

        if fx:
            landed_br, live = fx["ctl-landed"], fx["ctl-at-risk"]
            multi = fx["ctl-multi"]
            # The refs carry a per-run token so two runs can never collide; the
            # messages name the fixture ROLE, so the verdict output is identical
            # on every run (a token in the text would make each run differ).

            # ── arm 1: a squash-merged branch must read LANDED ─────────────
            v, row = verdict_for(classify_in(wt, landed_br), landed_br)
            check("ctl-landed (patch already on main) classifies LANDED", v == "landed", f"got {v!r}: {row}")
            if row:
                check(
                    "ctl-landed has >=1 commit on no remote and 0 at risk",
                    (row["commits_no_remote"] or 0) >= 1 and (row["at_risk_commits"] or 0) == 0,
                    f"noremote={row['commits_no_remote']} atrisk={row['at_risk_commits']}",
                )

            # ── arm 2: a genuinely unlanded branch must read AT RISK ───────
            v, row = verdict_for(classify_in(wt, live), live)
            check("ctl-at-risk (genuinely new commit) classifies AT RISK", v == "at-risk", f"got {v!r}")
            if row:
                check(
                    "ctl-at-risk reports >=1 at-risk commit",
                    (row["at_risk_commits"] or 0) >= 1,
                    f"atrisk={row['at_risk_commits']}",
                )

            # ── arm 3: the two arms disagree, so both directions bite ──────
            v_landed, _ = verdict_for(classify_in(wt, landed_br), landed_br)
            v_risk, _ = verdict_for(classify_in(wt, live), live)
            check(
                "the two arms are distinguishable (not one constant answer)",
                v_landed != v_risk,
                f"landed={v_landed!r} risk={v_risk!r}",
            )

            real_counts = {
                b: row["commits_no_remote"]
                for b, row in (
                    (live, verdict_for(classify_in(wt, live), live)[1]),
                    (landed_br, verdict_for(classify_in(wt, landed_br), landed_br)[1]),
                    (multi, verdict_for(classify_in(wt, multi), multi)[1]),
                )
                if row
            }

            # ── mutants: a broken classifier must fail these assertions ────
            mut_dir = tempfile.mkdtemp(prefix="sweepmut-")
            src = open(SWEEP_SRC).read()

            mutants = {
                "M1 always-AT-RISK (the false positive this issue is about)": src.replace(
                    "elif counts[\"plus\"] == 0:", "elif False:"
                ),
                "M2 always-LANDED (would hide real work)": src.replace(
                    "if counts[\"plus\"] == 0:", "if True:"
                ),
                "M3 counts refs instead of commits": src.replace(
                    'raw = out("rev-list", "--count", branch, "--not", f"--remotes={remote}")',
                    'raw = "1"',
                ),
            }
            for name, code in mutants.items():
                if code == src:
                    check(f"mutant {name} actually differs from the shipped sweep", False)
                    continue
                mp = os.path.join(mut_dir, "m.py")
                with open(mp, "w") as f:
                    f.write(code)
                wtm, _ = make_worktree(mp)
                try:
                    v, _ = verdict_for(classify_in(wtm, landed_br), landed_br)
                    if name.startswith("M1"):
                        check(f"mutant {name} fails arm 1", v != "landed", f"got {v!r}")
                    elif name.startswith("M2"):
                        vr, _ = verdict_for(classify_in(wtm, live), live)
                        check(f"mutant {name} fails arm 2", vr != "at-risk", f"got {vr!r}")
                    else:
                        # The constant-1 mutant is invisible on branches that hold
                        # exactly one commit. It is only observable on a branch
                        # holding several, so the mutant is asked about one of
                        # those instead.
                        vr, r2 = verdict_for(classify_in(wtm, multi), multi)
                        real_n = real_counts.get(multi)
                        if real_n is None:
                            real_n = (verdict_for(classify_in(wt, multi), multi)[1]
                                      or {}).get("commits_no_remote")
                        check(
                            f"mutant {name} fails the per-branch count",
                            r2 is not None
                            and real_n is not None
                            and r2["commits_no_remote"] != real_n,
                            f"mutant said {r2 and r2['commits_no_remote']}, real is {real_n}",
                        )
                finally:
                    run(["git", "-C", REPO, "worktree", "remove", "--force", wtm], None)
                    shutil.rmtree(os.path.dirname(wtm), ignore_errors=True)
    finally:
        # A run must leave nothing behind: the fixtures are real refs in the
        # caller's repo, and they pollute the very branch list the sweep measures
        # (three were once found sitting in a checkout as ctl-landed,
        # ctl-at-risk, ctl-multi). Remove the worktree, prune any stale worktree
        # admin entry, then delete exactly the fixture refs this run created.
        run(["git", "-C", REPO, "worktree", "remove", "--force", wt], None)
        shutil.rmtree(os.path.dirname(wt), ignore_errors=True)
        run(["git", "-C", REPO, "worktree", "prune"], None)
        for br in created:
            run(["git", "-C", REPO, "branch", "-D", br], None)

    passed = sum(1 for _, ok, _ in results if ok)
    print(f"\n=== {passed} checks: {passed} passed, {len(results) - passed} failed ===")
    return 0 if passed == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())