#!/usr/bin/env python3
"""Control for scripts/check-orphan-stashes.sh (#2094).

Run: python3 tests/unit/check_orphan_stashes_control.py
Exit: 0 = every case passed, 1 = a case failed.

The check reports stashes whose subject names a worktree that is no longer
registered. Its value depends entirely on being right about which worktrees ARE
registered, and that is easy to get wrong in the direction that hides a stash --
a stash at risk that no sweep can see is the entire problem #2094 describes.

So every case here builds its own repository in a temp directory: a real `git
init`, real worktrees, real stashes. Nothing is read from the live repo, no live
agent is consulted, and no case depends on which issues happen to be open.

The cases that matter most are the FALSE NEGATIVES -- a registered worktree whose
stash must NOT be reported, and the bash 3.2 case-folding trap that produced
exactly that failure during development.
"""
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
CHECK = ROOT / "scripts" / "check-orphan-stashes.sh"

failures = []


def run(cmd, cwd):
    return subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)


def sh(script, cwd):
    return run(["bash", str(script)], cwd)


def make_repo(tmp):
    """A repo with one commit, so a stash has something to stash."""
    d = pathlib.Path(tmp)
    run(["git", "init", "-q", "-b", "main"], d)
    run(["git", "config", "user.email", "c@example.invalid"], d)
    run(["git", "config", "user.name", "Control"], d)
    (d / "a.txt").write_text("one\n")
    (d / "b.txt").write_text("two\n")
    run(["git", "add", "-A"], d)
    run(["git", "commit", "-q", "-m", "init"], d)
    return d


def case(label, fn):
    tmp = tempfile.mkdtemp(prefix="orphan-stash-")
    try:
        ok, detail = fn(pathlib.Path(tmp))
    except Exception as exc:  # a raising case is a failing case
        ok, detail = False, "raised %r" % (exc,)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("  %-56s %s" % (label, "PASS" if ok else "FAIL"))
    if not ok:
        print("      %s" % detail[:150])
        failures.append(label)
    return ok


# ---------------------------------------------------------------- the orphans


def t_orphan_reported(tmp):
    """A stash from a worktree that was removed must be reported."""
    d = make_repo(tmp)
    wt = d / "wt-gone"
    run(["git", "worktree", "add", "-q", "-b", "worktree/gone-1", str(wt)], d)
    (wt / "a.txt").write_text("changed\n")
    run(["git", "add", "-A"], wt)
    run(["git", "stash", "-q", "-m", "chg1234"], wt)
    run(["git", "worktree", "remove", "--force", str(wt)], d)

    r = sh(CHECK, d)
    out = r.stdout
    ok = "gone-1" in out and "a.txt" in out and r.returncode == 0
    return ok, "rc=%d out=%r" % (r.returncode, out[:200])


def t_no_orphan_when_clean(tmp):
    """No stashes at all: nothing reported, exit 0."""
    d = make_repo(tmp)
    r = sh(CHECK, d)
    return (r.returncode == 0 and "orphan stashes: none" in r.stdout), \
        "rc=%d out=%r" % (r.returncode, r.stdout[:200])


def t_live_worktree_not_reported(tmp):
    """A stash whose worktree is STILL registered must NOT be reported.

    This is the false negative that matters. Reporting it would be noise; missing
    a real orphan is the #2094 defect.
    """
    d = make_repo(tmp)
    wt = d / "wt-live"
    run(["git", "worktree", "add", "-q", "-b", "worktree/live-2", str(wt)], d)
    (wt / "a.txt").write_text("changed\n")
    run(["git", "add", "-A"], wt)
    run(["git", "stash", "-q", "-m", "chg5678"], wt)

    r = sh(CHECK, d)
    ok = r.returncode == 0 and "orphan stashes: none" in r.stdout
    return ok, "rc=%d out=%r -- reported a LIVE stash" % (r.returncode, r.stdout[:250])


def t_plain_branch_stash_not_reported(tmp):
    """A stash made on a normal branch (not worktree/) is not an orphan claim.

    `main` is a registered branch, but even an unregistered plain branch is not
    asserting a missing worktree, so it is out of scope.
    """
    d = make_repo(tmp)
    run(["git", "checkout", "-q", "-b", "feature/plain-9"], d)
    (d / "a.txt").write_text("changed\n")
    run(["git", "add", "-A"], d)
    run(["git", "stash", "-q", "-m", "plain work"], d)

    r = sh(CHECK, d)
    ok = r.returncode == 0 and "orphan stashes: none" in r.stdout
    return ok, "rc=%d out=%r" % (r.returncode, r.stdout[:250])


def t_case_folded_match(tmp):
    """Case-insensitive branch match, so a LIVE stash is not misreported.

    Guards the bash 3.2 `${x,,}` trap: when that substitution failed during
    development, every registered stash looked orphaned.
    """
    d = make_repo(tmp)
    wt = d / "wt-case"
    run(["git", "worktree", "add", "-q", "-b", "worktree/MixedCase-3", str(wt)], d)
    (wt / "a.txt").write_text("changed\n")
    run(["git", "add", "-A"], wt)
    run(["git", "stash", "-q", "-m", "case work"], wt)

    r = sh(CHECK, d)
    ok = r.returncode == 0 and "orphan stashes: none" in r.stdout
    return ok, "rc=%d out=%r -- case-folding match failed" % (r.returncode, r.stdout[:250])


def t_two_orphans(tmp):
    """Both orphans reported, counted."""
    d = make_repo(tmp)
    for name in ("alpha-1", "beta-2"):
        wt = d / ("wt-" + name)
        run(["git", "worktree", "add", "-q", "-b", "worktree/" + name, str(wt)], d)
        (wt / "a.txt").write_text(name + "\n")
        run(["git", "add", "-A"], wt)
        run(["git", "stash", "-q", "-m", "chg-" + name], wt)
        run(["git", "worktree", "remove", "--force", str(wt)], d)

    r = sh(CHECK, d)
    out = r.stdout
    ok = ("alpha-1" in out and "beta-2" in out
          and "orphan stashes: 2" in out and r.returncode == 0)
    return ok, "rc=%d out=%r" % (r.returncode, out[:250])


def t_never_blocks(tmp):
    """The check must exit 0 even when it finds orphans.

    It runs inside a warn-never-block audit; work at risk must never stop a
    session from starting.
    """
    d = make_repo(tmp)
    wt = d / "wt-block"
    run(["git", "worktree", "add", "-q", "-b", "worktree/block-4", str(wt)], d)
    (wt / "a.txt").write_text("x\n")
    run(["git", "add", "-A"], wt)
    run(["git", "stash", "-q", "-m", "blocker"], wt)
    run(["git", "worktree", "remove", "--force", str(wt)], d)

    r = sh(CHECK, d)
    return (r.returncode == 0 and "block-4" in r.stdout), \
        "rc=%d -- the check BLOCKED on an orphan" % r.returncode


def t_runs_without_bash4(tmp):
    """No bash-4-only builtin may be used.

    macOS ships bash 3.2; `mapfile` and `${x,,}` are both bash 4+. A missing one
    does not crash the script -- it silently changes the answer.
    """
    d = make_repo(tmp)
    wt = d / "wt-b34"
    run(["git", "worktree", "add", "-q", "-b", "worktree/b34-5", str(wt)], d)
    (wt / "a.txt").write_text("x\n")
    run(["git", "add", "-A"], wt)
    run(["git", "stash", "-q", "-m", "b34"], wt)
    run(["git", "worktree", "remove", "--force", str(wt)], d)

    r = sh(CHECK, d)
    src = CHECK.read_text()
    # Strip comments before scanning, or an explanatory comment that has to
    # NAME the bash-4 construct trips the check that forbids it.
    code = "\n".join(l.split("#", 1)[0] for l in src.splitlines())
    clean = ("mapfile" not in code) and ("${" not in code or ",," not in code)
    ok = clean and "b34-5" in r.stdout and "bad substitution" not in r.stderr \
        and "command not found" not in r.stderr
    return ok, "bash4-only construct in code, or wrong output: rc=%d err=%r" % (
        r.returncode, r.stderr[:150])


def main():
    print("orphan-stash check control (#2094)\n")
    case("an orphaned stash is reported with its files", t_orphan_reported)
    case("a repo with no stashes reports none", t_no_orphan_when_clean)
    case("a LIVE worktree's stash is NOT reported", t_live_worktree_not_reported)
    case("a plain-branch stash is NOT reported", t_plain_branch_stash_not_reported)
    case("case-folded branch match stays live", t_case_folded_match)
    case("two orphans are both reported and counted", t_two_orphans)
    case("finding an orphan never blocks (exit 0)", t_never_blocks)
    case("no bash-4-only builtin; bash 3.2 clean", t_runs_without_bash4)
    print()
    if failures:
        print("FAILED: %d case(s): %s" % (len(failures), "; ".join(failures)))
        return 1
    print("OK: %d cases passed" % 8)
    return 0


if __name__ == "__main__":
    sys.exit(main())