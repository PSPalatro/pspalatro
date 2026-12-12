#!/usr/bin/env python3
"""Control for #2156: `is_nested_cwd` had no direct assertions.

#2133/`2ea9f662` replaced the substring test

    "/.worktrees/" in cwd

with a real predicate: find the worktree that OWNS `cwd`, then ask whether that
worktree sits inside another that is not the primary, realpath throughout. The
replacement is correct and its docstring reasons through all three shapes.

The gap was that the predicate itself was never called by name. `grep -ic
is_nested_cwd tests/unit/dispatch_conflict_dirs_control.py` returns 0, and
replacing the whole body with the old substring logic still passed that file.

HONEST SCOPE — what was already covered, and what was not
----------------------------------------------------------
Measured before writing this, by replacing the body with `return "/.worktrees/" in
cwd` and re-running the existing controls:

  dispatch_nested_cwd_control.py    rc 1 — 3 of its 21 checks DO bite
                                      ("an ordinary .worktrees/ worktree is NOT
                                       nested", "a subdirectory of an ordinary
                                       worktree is NOT nested", "an ordinary
                                       worktree is NOT skipped from dispatch")
  dispatch_conflict_dirs_control.py rc 0 — passes, as #2156 reports

So #2156's claim is right about `dispatch_conflict_dirs_control.py` and too broad
about the tree as a whole: the `False` cases were already covered indirectly,
through `agents()`. What was NOT covered anywhere:

  * the TRUE case — `wt-a/.worktrees/y`, the only shape that SHOULD be nested.
    The existing fixture builds an ordinary `<repo>/.worktrees/<name>` worktree and
    no chain, so nothing proved the new logic still detects the hazard #2000 exists
    to close. A control covering only the three `False` rows would pass against the
    old substring logic just as well, which is why #2156 singles this row out;

  * the predicate's own contract, tested at its boundary rather than inferred from
    a caller's skip list. `agents()` conflating the predicate with dispatch policy
    is one refactor away from the coverage vanishing again.

So the five required rows are asserted here directly against `is_nested_cwd`,
with the TRUE row built as a real nested chain.

Usage:  python3 tests/unit/dispatch_is_nested_cwd_control.py
Exit 0 when every case behaves; non-zero with the failing cases named.
"""

import importlib.util
import os
import pathlib
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
DISPATCH = HERE.parent.parent / "scripts" / "dispatch.py"

spec = importlib.util.spec_from_file_location("dispatch_is_nested_mod", DISPATCH)
assert spec and spec.loader, "cannot load scripts/dispatch.py"
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

fails: list[str] = []
passes = 0


def check(cond, label):
    global passes
    if cond:
        print(f"  PASS: {label}")
        passes += 1
    else:
        print(f"  FAIL: {label}")
        fails.append(label)


def probe(worktrees, primary, cwd, expected, note):
    """Drive the REAL is_nested_cwd against a fixture worktree set.

    `expected` is the boolean the predicate must return and `note` says which case
    this is. The predicate memoises `git worktree list` in `mod._worktree_paths`,
    so the cache is primed directly and dropped per case; the module globals are
    set via setattr because the type checker cannot see them through a ModuleType.

    Everything else -- realpath, the longest-prefix owner search, the primary
    exclusion -- is shipped code. Nothing here reads a live worktree: every path
    is under a TemporaryDirectory.
    """
    real_primary = os.path.realpath(str(primary))
    real_paths = [os.path.realpath(str(w)) for w in worktrees]
    setattr(mod, "_worktree_paths", set(real_paths))
    setattr(mod, "_primary_worktree", real_primary)
    try:
        got = mod.is_nested_cwd(str(cwd))
    finally:
        setattr(mod, "_worktree_paths", None)
        setattr(mod, "_primary_worktree", None)
    check(got is expected, f"is_nested_cwd is {expected} -- {note}")
    return got


print("is_nested_cwd direct assertions (#2156)")
print()

with tempfile.TemporaryDirectory(prefix="isnested-") as td:
    root = pathlib.Path(td) / "repo"
    # The shapes, all real directories on disk. `wt_a` is an ordinary worktree at
    # the shared documented location; `y` is a worktree inside it -- the one shape
    # that is genuinely nested.
    wt_a = root / ".worktrees" / "wt-a"
    chain = wt_a / ".worktrees" / "y"
    for p in (root, wt_a, chain, chain / "src", wt_a / "src"):
        p.mkdir(parents=True, exist_ok=True)

    # Row 1: the primary checkout itself is never nested.
    probe([root, wt_a], root, root, False, "the primary checkout itself")
    print(f"    (primary checkout: {root})")

    # Row 2: <repo>/.worktrees/wt-a -- documented and legitimate (#2112 false positive).
    probe([root, wt_a], root, wt_a, False, "an ordinary worktree at <repo>/.worktrees/wt-a (the #2112 false positive)")
    print(f"    (ordinary worktree: {wt_a})")

    # Row 3: a subdirectory of an ordinary worktree is still that worktree.
    probe([root, wt_a], root, wt_a / "src", False, "a subdirectory of an ordinary worktree")
    print(f"    (subdir of ordinary worktree: {wt_a / 'src'})")

    # Row 4: <repo>/.worktrees/wt-a/.worktrees/y -- the real chain. THE case that
    # must be True, and the one no existing control builds. Without it a control
    # could pass against the old substring logic by only covering False rows.
    probe([root, wt_a, chain], root, chain, True, "wt-a/.worktrees/y, the real chain -- the only shape that IS nested")
    print(f"    (nested chain: {chain})")

    # A subdirectory of the nested worktree is still nested -- ownership is by
    # longest-prefix, so a deeper cwd must not fall back to wt_a.
    probe([root, wt_a, chain], root, chain / "src", True, "a subdirectory of the nested worktree (longest-prefix ownership)")
    print(f"    (subdir of nested chain: {chain / 'src'})")

    # Row 5: empty / unreadable -> False, never an exception.
    setattr(mod, "_worktree_paths", set())
    setattr(mod, "_primary_worktree", None)
    empty = mod.is_nested_cwd("")
    check(empty is False, "is_nested_cwd is False for an empty cwd (no exception)")
    setattr(mod, "_worktree_paths", None)
    setattr(mod, "_primary_worktree", None)

    # An unknown path inside no known worktree -> False.
    outside = pathlib.Path(td) / "elsewhere"
    outside.mkdir(exist_ok=True)
    probe([root, wt_a], root, outside, False, "a path inside no known worktree")
    print(f"    (outside every known worktree: {outside})")

    # The .herdr fleet shape -- this is the row #2112 says the substring test never
    # fired for, because `.herdr/worktrees/...` contains no `/.worktrees/`. It is
    # only nested when its OWNING worktree is itself inside another.
    pool = pathlib.Path(td) / "pool" / "PSP-latro-1" / "agent-g"
    pool.mkdir(parents=True, exist_ok=True)
    probe([root, pool], root, pool, False, "a .herdr pool worktree that is not in a chain")
    print(f"    (.herdr pool worktree, not in a chain: {pool})")

    # The same pool, now nested inside another worktree -> must read True.
    inner = wt_a / ".worktrees" / "pool2"
    inner.mkdir(parents=True, exist_ok=True)
    probe([root, wt_a, inner], root, inner, True, "a .herdr pool worktree that IS inside a chain")
    print(f"    (.herdr pool worktree inside a chain: {inner})")

print()
if fails:
    print(f"dispatch-is-nested-cwd-control: {len(fails)} FAILED of {passes + len(fails)}")
    for f in fails:
        print(f"  - {f}")
    sys.exit(1)
print(f"dispatch-is-nested-cwd-control: all {passes} checks passed")
sys.exit(0)