#!/usr/bin/env python3
"""Control for #2112's second claim: `busy_dirs` was write-only.

The issue reports that `scripts/dispatch.py` computed

    busy_dirs: dict[str, list[str]] = {}
    for a in fleet:
        ...
        for d in touches(a["cwd"], DEFAULT_CONFLICT_DIRS):
            busy_dirs.setdefault(d, []).append(a["name"])

and never read it again, so the rule the module docstring advertises --
"never propose a second agent into a directory another running agent has
already claimed" -- was documented but not enforced.

`dispatch_nested_cwd_control.py` covers the OTHER #2112 claim (the `is_nested`
predicate) and drives `agents()`. This control drives `propose()` itself,
because that is the only function where `busy_dirs` is consulted: a control that
only exercised `agents()` would pass identically before and after the fix, which
is precisely the failure mode this file exists to rule out.

Hermetic by construction: every filesystem path is a TemporaryDirectory, every
external command is answered by the local `fake_run` below, and no live worktree,
stash or GitHub issue is read. Nothing here touches the fleet.

Run: python3 tests/unit/dispatch_conflict_dirs_control.py
"""
import importlib.util
import io
import json
import os
import pathlib
import re
import subprocess
import sys
import tempfile
import types
import contextlib

HERE = pathlib.Path(__file__).resolve().parent
DISPATCH = HERE.parent.parent / "scripts" / "dispatch.py"

spec = importlib.util.spec_from_file_location("dispatch_conflict_mod", DISPATCH)
assert spec and spec.loader, "cannot load scripts/dispatch.py"
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

fails: list[str] = []


def check(ok: bool, label: str) -> None:
    print(("  PASS: " if ok else "  FAIL: ") + label)
    if not ok:
        fails.append(label)


def make_tree(root: pathlib.Path, dirs: list[str]) -> None:
    """Create a worktree-shaped tree holding `dirs` (plus a marker file)."""
    for d in dirs:
        (root / d).mkdir(parents=True, exist_ok=True)
    (root / "MARKER").write_text("x\n", encoding="utf-8")


# The fleet, as (name, status, worktree path) -- status is what the code reads as
# `a["status"]`, and only NON-idle agents contribute to busy_dirs.
FLEET = [
    # busy: holds src/ in its own tree
    ("agent-busy", "running", "wt-busy"),
    # idle, and also holds src/ in a DIFFERENT tree -> must be blocked
    ("agent-idle-src", "idle", "wt-idle-src"),
    # idle, holds no conflict directory -> must stay eligible
    ("agent-idle-clean", "idle", "wt-idle-clean"),
]


def run_propose(td, rows, worktrees, primary, conflict_dirs=None, legacy=False):
    """Call the REAL propose() against fixture inputs.

    Stubs only the three seams propose() reaches for: `agents()` (herdr), the
    git/gh calls behind repo_root()/held_leases(), and the filesystem. The
    busy_dirs computation and the filter that reads it are the shipped code.
    """
    real_root = os.path.realpath(primary)
    real_wts = [os.path.realpath(w) for w in worktrees]
    lease_lines = ""

    original_run = mod.run

    def fake_run(cmd, cwd=None):
        # repo_root()
        if cmd[:3] == ["git", "rev-parse", "--show-toplevel"]:
            return 0, real_root + "\n", ""
        # the worktree list, for the is_nested predicate inside agents()
        if cmd[:2] == ["git", "worktree"]:
            lines = []
            for w in real_wts:
                lines += [f"worktree {w}", "HEAD abc123", "branch refs/heads/f", ""]
            return 0, "\n".join(lines) + "\n", ""
        # Any other git call: answer from the REAL temp repos rather than a
        # canned string. The #2116 "worktree state UNKNOWN" guard refuses to
        # assume a tree is clean when its git calls are unanswerable, which would
        # block every idle agent in this fixture for a reason that has nothing to
        # do with the conflict rule under test.
        if cmd[:1] == ["git"]:
            wd = cwd or td
            p = subprocess.run(cmd, cwd=wd, capture_output=True, text=True)
            return p.returncode, p.stdout, p.stderr
        # gh issue list. There MUST be an open issue here: `proposals` is a list
        # of (agent, issue) PAIRS, so with no issues at all nothing is ever
        # proposed and "the conflicting agent was proposed rather than blocked"
        # becomes unobservable -- the one contrast #2112 is about. Two issues so
        # both idle agents have something they could be given.
        if cmd[:2] == ["gh", "issue"]:
            # #2158: the bodies are NOT empty. The conflict rule is now evaluated
            # per issue from the sources its body names, and it fails CLOSED -- an
            # unreadable issue clashes with every conflict directory. An empty
            # body here would therefore make BOTH fixture issues clash with
            # everything, and the "the rule is not block everything" assertion
            # below could not distinguish that from a real regression. Naming
            # `src/audit.c` makes the clash real and scoped, which is the
            # condition the assertion is actually about.
            issues = [{"number": 9101, "title": "[test] fixture issue A",
                       "labels": [], "body": "fixes `src/audit.c`"},
                      {"number": 9102, "title": "[test] fixture issue B",
                       "labels": [], "body": "fixes `src/other.c`"},
                      # #2158: names a conflict directory the BUSY agent does not
                      # hold, so it is dispatchable. The "not block everything"
                      # assertion below is only meaningful if at least one issue
                      # in the fixture can actually be proposed.
                      {"number": 9103, "title": "[test] fixture issue C",
                       "labels": [], "body": "fixes `tests/unit/targets.mk`"}]
            return 0, json.dumps(issues), ""
        if cmd[:1] == ["gh"]:
            return 0, "[]", ""
        # herdr agent list
        payload = json.dumps({
            "result": {"agents": [
                {"name": r["name"], "pane_id": r.get("pane_id", ""),
                 "agent_status": r.get("agent_status", ""),
                 "foreground_cwd": r.get("foreground_cwd", "")}
                for r in rows
            ]}
        })
        return 0, payload, ""

    mod.run = fake_run
    mod._worktree_paths = None
    mod._primary_worktree = None
    # #2003's in-flight guard lives in dispatch_worktree and resolves the owning
    # repo from real git metadata; an unresolved tree is refused as UNKNOWN,
    # which would block every idle agent here for a reason unrelated to #2112.
    # Each fixture repo is a fresh single-commit repo with no remote, so
    # "nothing in flight" is the true answer and can be stated directly.
    mod.dt = types.SimpleNamespace(
        in_flight_or_none=lambda cwd: {"in_flight": False, "unmerged": 0,
                                       "dirty": 0, "branch": "main",
                                       "repo": real_root, "unknown": False})
    old_cwd = os.getcwd()
    try:
        os.chdir(td)
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf), contextlib.redirect_stderr(buf):
            try:
                if legacy:
                    # The pre-#2112 signature: no conflict_dirs at all.
                    rep = mod.propose(None)
                else:
                    rep = mod.propose(None, conflict_dirs=conflict_dirs)
            except SystemExit as e:
                return None, buf.getvalue()
            except TypeError as e:
                # #2112: an unfixed dispatch.py has no `conflict_dirs` parameter
                # at all. Turn that into a REPORTED failure rather than a
                # traceback, so reverting the fix fails this control with a
                # readable reason instead of dying before the headline claim is
                # ever checked. Without this the control exits non-zero on main
                # for the wrong reason -- which looks like a passing guard to
                # anyone reading only the exit code.
                rep = {"__error__": f"propose() rejected conflict_dirs: {e}"}
        return rep, buf.getvalue()
    finally:
        os.chdir(old_cwd)
        mod.run = original_run
        mod._worktree_paths = None
        mod._primary_worktree = None


with tempfile.TemporaryDirectory() as td:
    td = pathlib.Path(td)
    primary = td / "repo"
    primary.mkdir()
    # #2158: the fixture issues name `src/audit.c` and `src/other.c`, and
    # `issue_dirs` resolves a named path against the REPO ROOT -- the primary
    # worktree -- not against each agent's tree. Without these files the names do
    # not resolve, `issue_dirs` returns None (fail closed), and every issue
    # clashes with everything: which would make the "not block everything"
    # assertion below fail for the wrong reason.
    (primary / "src").mkdir(parents=True, exist_ok=True)
    (primary / "src" / "audit.c").write_text("int audit;\n", encoding="utf-8")
    (primary / "src" / "other.c").write_text("int other;\n", encoding="utf-8")
    (primary / "tests" / "unit").mkdir(parents=True, exist_ok=True)
    (primary / "tests" / "unit" / "targets.mk").write_text("X =\n", encoding="utf-8")

    # Every worktree carries src/ except the "clean" one -- that difference is
    # what makes the blocked/eligible split observable.
    # Every agent's worktree is built from SRC, so all ten-in-the-real-fleet
    # hold every conflict directory. #2158 is precisely that observation: the
    # old per-AGENT rule read that as a global mutex. To keep #2112's protection
    # observable under the new per-ISSUE rule, the BUSY agent's tree holds only
    # `src` -- so an issue naming `tests/unit/...` is genuinely free while one
    # naming `src/...` genuinely clashes. Both halves are then assertions, not
    # assumptions.
    SRC = list(mod.DEFAULT_CONFLICT_DIRS)
    print("DEFAULT_CONFLICT_DIRS =", SRC)
    BUSY_DIRS = [d for d in SRC if d == "src"]

    wts = {}
    for name, status, dirname in FLEET:
        p = td / dirname
        if name == "agent-idle-clean":
            make_tree(p, ["docs"])          # holds no conflict directory
        elif name == "agent-busy":
            make_tree(p, BUSY_DIRS)         # holds src/ ONLY -> tests/unit is free
        else:
            make_tree(p, SRC)               # holds every conflict directory
        # A real git repo with one clean commit: the #2116 unmerged-work guard
        # reads real git output and blocks any tree it cannot vouch for, so a
        # plain directory would be refused for a reason unrelated to #2112.
        env = dict(os.environ, GIT_AUTHOR_NAME="c", GIT_AUTHOR_EMAIL="c@c.i",
                   GIT_COMMITTER_NAME="c", GIT_COMMITTER_EMAIL="c@c.i")
        subprocess.run(["git", "init", "-q", "-b", "main"], cwd=p, env=env,
                       capture_output=True)
        subprocess.run(["git", "add", "-A"], cwd=p, env=env, capture_output=True)
        subprocess.run(["git", "commit", "-q", "-m", "i"], cwd=p, env=env,
                       capture_output=True)
        wts[dirname] = p

    rows = [{"name": n, "pane_id": f"p-{n}", "agent_status": s,
             "foreground_cwd": str(wts[d])} for n, s, d in FLEET]

    rep, out = run_propose(td, rows, [str(p) for p in wts.values()], str(primary))

    check(rep is not None, "propose() returned a report (did not exit)")
    if rep is not None and "__error__" in rep:
        # #2112: an unfixed dispatch.py has no `conflict_dirs` parameter, so the
        # headline claim cannot be asked the new way. Report that as a FAILURE,
        # then ask it the OLD way -- propose(include, exclude), no conflict_dirs
        # at all -- because on an unfixed file that is the only signature there
        # is, and it is exactly the code path #2112 reports as write-only. The
        # idle agent must come back PROPOSED there; if it does, the claim is
        # demonstrated rather than merely asserted.
        check(False, f"propose() accepts conflict_dirs ({rep['__error__']})")
        legacy, _ = run_propose(td, rows, [str(p) for p in wts.values()],
                               str(primary), legacy=True)
        if legacy is None or "__error__" in legacy:
            check(False, "propose() ran without conflict_dirs (legacy signature)")
        else:
            legacy_blocked = [b["why"] for b in legacy["unassigned"]
                              if b["issue"] == "-"]
            legacy_proposed = " ".join(str(p) for p in legacy["proposals"])
            check(not any("agent-idle-src" in w for w in legacy_blocked),
                  "REVERTED: without the fix, the conflicting idle agent is NOT "
                  "blocked (this is the bug)")
            check("agent-idle-src" in legacy_proposed,
                  "REVERTED: without the fix, the conflicting idle agent is "
                  "proposed (busy_dirs is write-only)")
    if rep is None:
        print("  (output was:", out.strip()[:400], ")")
    elif "__error__" not in rep:
        blocked_whys = [b["why"] for b in rep["unassigned"] if b["issue"] == "-"]
        proposed_agents = " ".join(str(p) for p in rep["proposals"])

        # THE HEADLINE CLAIM, restated for the per-issue rule (#2158). Under
        # #2112's per-agent rule EVERY agent here was blocked outright, because
        # every worktree contains src/. Under the per-issue rule the two src/
        # issues are refused while the tests/unit one is paired -- and which
        # AGENT gets it depends only on pairing order, not on what its own
        # worktree contains. So the assertions are about the ISSUES, which is
        # where the rule now lives.
        proposed_issues = {pr["issue"] for pr in rep["proposals"]}
        check(9103 in proposed_issues,
              "an issue touching NO busy directory IS proposed "
              "(the rule is not 'block everything')")
        check(not ({9101, 9102} & proposed_issues),
              "issues naming src/ are NOT proposed while an agent holds src/ "
              "(busy_dirs is read, not write-only -- #2112 still enforced)")

        # The block reason must name the clashing ISSUES, the DIRECTORY and the
        # HOLDING agent, or an operator cannot act on it. Observed shape:
        #   "agent X would clash on #9101 (touches ['src']) already claimed by
        #    ['agent-busy']; #9102 ..."
        check(any("9101" in w and "9102" in w for w in blocked_whys),
              "the block reason names the clashing ISSUES by number")
        clash_reason = next((w for w in blocked_whys if "already claimed by" in w), "")
        check(any(d in clash_reason for d in SRC),
              "the block reason names the conflicting directory")
        check("agent-busy" in clash_reason,
              "the block reason names the busy agent that already holds it")

        # busy_dirs counts only NON-idle agents. An idle agent must not be able
        # to block another idle agent, or a fleet of idlers would deadlock.
        # #2158: under the per-issue rule this is no longer about WHICH agent
        # holds a directory -- it is about whether the named holder is idle. The
        # claim is unchanged; the evidence for it is that no block reason ever
        # names an idle agent as the party already holding the directory.
        check(not any(re.search(r"already claimed by \['agent-idle", w)
                      for w in blocked_whys),
              "a block reason never names an IDLE agent as the holder "
              "(idle agents cannot block each other)")

    # ── --dirs is a real flag, and it widens the check ───────────────────────
    # The docstring advertised `--dirs src/ui,src/screen` with no argparse entry,
    # so the documented invocation exited 2. Assert on the parser directly: that
    # is the claim, and the enforcement path above would not notice either way.
    print("\n--dirs plumbing:")
    import argparse
    found = None
    for name in dir(mod):
        obj = getattr(mod, name)
        if isinstance(obj, argparse.ArgumentParser):
            found = obj
            break
    if found is None:
        # build_main() constructs the parser locally; assert via the source text
        src = DISPATCH.read_text(encoding="utf-8")
        check('"--dirs"' in src,
              "--dirs has an argparse entry (the docstring's invocation parses)")
        check("conflict_dirs=args.dirs" in src or "conflict_dirs=args.dirs" in src.replace(" ", ""),
              "--dirs is passed through to propose(conflict_dirs=...)")
    else:
        ns = found.parse_args(["--dirs", "src/ui", "src/screen"])
        check(getattr(ns, "dirs", None) == ["src/ui", "src/screen"],
              "--dirs parses as a repeatable directory list")

    # prove --dirs changes the DECISION, not just the parser
    wd = td / "wt-dirs"
    make_tree(wd, ["src", "tests/unit"])
    rows2 = [{"name": "agent-busy", "pane_id": "pb", "agent_status": "running",
              "foreground_cwd": str(wts["wt-busy"])},
             {"name": "agent-idle-dirs", "pane_id": "pd", "agent_status": "idle",
              "foreground_cwd": str(wd)}]
    rep2, _ = run_propose(td, rows2, [str(p) for p in wts.values()] + [str(wd)],
                      str(primary), conflict_dirs=["docs"])
    blocked2 = ([b["why"] for b in rep2["unassigned"] if b["issue"] == "-"]
                if rep2 and "__error__" not in rep2 else [])
    check(not any("agent-idle-dirs" in w for w in blocked2),
          "--dirs can NARROW the check: 'docs' conflicts nothing, so no block")

print()
if fails:
    print("dispatch-conflict-dirs-control: %d FAILED" % len(fails))
    for f in fails:
        print("   -", f)
    sys.exit(1)
print("dispatch-conflict-dirs-control: all checks passed")
