#!/usr/bin/env python3
"""Control for #2158: the conflict rule must key on the ISSUE, not the agent's cwd.

The bug, as demonstrated rather than asserted: with all ten agents idle, dispatch
proposed three pairs. One agent took #2161 and twenty seconds later the other two
read "holds ['src', 'tests/unit'] already claimed by" -- including #2157, which
touches only scripts/. Every agent worktree contains src/, so a per-agent check
always answers "yes" and one non-idle agent excludes the whole fleet.

The direction that matters is the FAILING one. An issue whose sources cannot be
read must be treated as clashing with EVERYTHING, never as clashing with nothing.
#2108 (verify-fix-sha exiting 0 on an unreadable claim) and #2124 (the reachability
guard going green on a stale baseline) both failed in this repo in the same week,
in opposite directions, and both were invisible because the gate looked fine.

Run: python3 tests/unit/dispatch_issue_dirs_control.py
"""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path.insert(0, str(ROOT / "scripts"))

from dispatch_issue_dirs import issue_dirs  # noqa: E402

DIRS = ["src", "tests/unit", "scripts"]
fails: list[str] = []


def check(ok: bool, label: str) -> None:
    print(("  PASS: " if ok else "  FAIL: ") + label)
    if not ok:
        fails.append(label)


print("fail-closed direction (the half that must never regress):")
check(issue_dirs(str(ROOT), "", DIRS) is None,
      "an issue with an empty body is UNKNOWN -> clashes with everything")
check(issue_dirs(str(ROOT), "it is broken and must be fixed", DIRS) is None,
      "an issue naming no path at all is UNKNOWN -> clashes with everything")
check(issue_dirs(str(ROOT), "fixes `docs/README.md` only", DIRS) is None,
      "an issue naming only files OUTSIDE every conflict dir is UNKNOWN, not 'no conflict'")
check(issue_dirs(str(ROOT), "see `scripts/no_such_file_xyz.py`", DIRS) is None,
      "an issue naming a file that does not exist is UNKNOWN -> clashes with everything")

print("\nnarrowing (the half that unblocks the fleet):")
check(issue_dirs(str(ROOT), "fixes `scripts/check-doc-index.py`", DIRS) == {"scripts"},
      "a scripts/-only issue is scoped to scripts/ alone")
check(issue_dirs(str(ROOT), "fixes `src/audio.c`", DIRS) == {"src"},
      "a src/-only issue is scoped to src/ alone")
check(issue_dirs(str(ROOT), "`scripts/dispatch.py:894` and `src/audio.c`", DIRS)
      == {"scripts", "src"},
      "a trailing :line reference is stripped, and both dirs are reported")
check(issue_dirs(str(ROOT), "the guard is in `check-test-reachability.py`", DIRS)
      == {"scripts"},
      "a bare basename resolves when it is UNIQUE in the tree")

print("\nthe behaviour #2158 asks for, end to end:")
scripts_only = issue_dirs(str(ROOT), "fixes `scripts/dispatch.py`", DIRS)
check(scripts_only is not None and not (scripts_only & {"src"}),
      "a scripts/-only issue does NOT collide with an agent holding src/")
src_only = issue_dirs(str(ROOT), "fixes `src/audio.c`", DIRS)
check(src_only is not None and "src" in src_only,
      "a src/-touching issue still DOES collide with an agent holding src/")

print("\nregression guard against the silent hole:")
amb = issue_dirs(str(ROOT), "fixes `Makefile`", DIRS)   # not unique in this tree
check(amb is None,
      "an AMBIGUOUS basename resolves to nothing rather than to a guess")

print()
if fails:
    print("dispatch-issue-dirs-control: %d FAILED" % len(fails))
    for f in fails:
        print("   -", f)
    sys.exit(1)
print("dispatch-issue-dirs-control: all checks passed")