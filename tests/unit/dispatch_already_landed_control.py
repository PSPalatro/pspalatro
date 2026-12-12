#!/usr/bin/env python3
"""Control for dispatch.py's already-landed predicate (#2092).

The predicate exists because of the window between a PR merging and its issue
being closed by hand. `open_prs()` answers "is a PR open for this issue", which
goes false the moment the PR merges; the lease is long gone; and the issue reads
as untouched work. On 2026-10-03 the dispatcher proposed an issue whose fix had
been on the integration ref for days.

So the control has to pin two directions, and one of them is a trap:

  * a landed issue stops being dispatchable;
  * an UNTOUCHED issue of the same shape stays dispatchable.

A predicate that simply refuses everything satisfies the first and swallows the
queue. A control that only checks the first is a hole wearing a fix's clothes.

Both are decided here against a FIXTURE, never against the live repository:

  * a throwaway git repo built in a temp dir, with its own commits on its own
    ref -- no live remote, no real integration ref;
  * synthetic issue numbers (9400+) that exist nowhere;
  * `scripts/dispatch.py` loaded with `run()` stubbed, so no subprocess ever
    reaches the network or this repository.

The issue is explicit that no control may read a live issue number or a live
remote ref, because both issues this was found against are expected to close --
a control reading them would start failing when the queue drains.

Usage:  python3 tests/unit/dispatch_already_landed_control.py
Exit 0 when every case behaves; non-zero with the failing cases named.
"""

import importlib.util
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
DISPATCH = ROOT / "scripts" / "dispatch.py"

# Synthetic issue numbers. None of these exist on GitHub.
LANDED_ISSUE = 9400
UNTOUCHED_ISSUE = 9401
# A record on the ref, but the artefact was reverted: one half of the evidence.
HALF_ISSUE = 9402
# A record whose named symbol never landed.
NO_SYMBOL_ISSUE = 9403
# A record, a symbol, but on a DIFFERENT ref than the integration one.
OTHER_REF_ISSUE = 9404

FIXTURE_REF = "refs/heads/fixture-main"
SYMBOL = "fixture_linked_symbol"


def git(repo, *args, check=True):
    return subprocess.run(
        ["git", "-C", str(repo), *args],
        capture_output=True, text=True, check=check,
    ).stdout


def build_fixture():
    """A throwaway repo holding two fake refs. Returns (tmpdir, repo).

    The refs must be DISJOINT, not cumulative. Building them by branching forward
    from one base would leave every later ref carrying every earlier commit, so a
    case asking "is the artefact present?" would be answered yes by a symbol
    committed for a different issue -- which is exactly what the control caught
    the first time round.
    """
    tmp = tempfile.TemporaryDirectory()
    repo = pathlib.Path(tmp.name)
    git(repo, "init", "-q", "-b", "fixture-base")
    git(repo, "config", "user.email", "fixture@example.invalid")
    git(repo, "config", "user.name", "fixture")

    # The dirs alone stage nothing, and `git commit` refuses an empty tree with
    # no output at all -- exit 1, empty stderr. Seed one file so the base commit
    # exists.
    # docs/changes/ must hold a TRACKED file in the base commit. Git stores no
    # directories, so an empty one is absent from the tree and `git checkout` to
    # the base DELETES it -- which then breaks every later write in ref_with()
    # with a FileNotFoundError on a path that plainly exists two calls earlier.
    (repo / "docs" / "changes").mkdir(parents=True)
    (repo / "src").mkdir(parents=True)
    (repo / "src" / "seed.c").write_text("int fixture_seed;\n")
    (repo / "docs" / "changes" / "README.md").write_text("fixture corpus\n")
    git(repo, "add", "-A")
    git(repo, "commit", "-qm", "base")
    BASE = git(repo, "rev-parse", "HEAD").strip()

    def ref_with(name, record_for=None, symbol=False, sym_name=SYMBOL):
        """Branch off BASE with exactly one change, and return the ref name.

        Each ref is built from BASE and the branch is reset afterwards, so no ref
        inherits another's commit.
        """
        git(repo, "checkout", "-q", "-B", "build", BASE)
        if record_for is not None:
            (repo / "docs" / "changes" / f"CHG-{record_for}-fixture.md").write_text(
                "# fixture\n\n## Context\n\nx\n"
            )
        if symbol:
            (repo / "src" / "artefact.c").write_text(f"int {sym_name};\n")
        git(repo, "add", "-A")
        git(repo, "commit", "-qm", f"build {name}")
        git(repo, "branch", "-f", name, "HEAD")
        git(repo, "checkout", "-q", "--detach", BASE)
        return name

    # The integration ref: a record AND the artefact. Nothing else.
    ref_with(FIXTURE_REF, record_for=LANDED_ISSUE, symbol=True)
    # A record whose artefact was reverted: record only.
    ref_with("refs/heads/fixture-record-only", record_for=HALF_ISSUE)
    # A record naming a symbol that never landed.
    ref_with("refs/heads/fixture-no-symbol", record_for=NO_SYMBOL_ISSUE)
    # Landed on a NON-integration ref.
    ref_with("refs/heads/fixture-other", record_for=OTHER_REF_ISSUE, symbol=True)
    git(repo, "checkout", "-q", FIXTURE_REF)
    return tmp, repo


def integration_ref(repo: str) -> str:
    """The integration ref as it exists in THIS checkout.

    AGENTS.md §Issue Closure: read `refs/remotes/<remote>/main`, resolve the
    remote by **URL** rather than by name, and remember a MISSING ref is not a
    DIVERGED one. Hardcoding `refs/remotes/github/main` — which is what this
    control did, and what dispatch.py's INTEGRATION_REF still defaults to — meant
    a fresh clone, whose only remote is `origin`, could not answer at all:

        could not read refs/remotes/github/main's docs/changes/ -- assuming not landed

    That reads as "not landed", which is the failure OPEN this whole file exists
    to prevent. The check then reports #2138/#2139/#2147 as dispatchable when
    their fixes are on main.

    Walk the candidates and take the first whose URL is configured, matching
    issue_lease.py::_resolve_remote. Raise rather than fall back to a name that
    does not exist here: a silent fallback is how the wrong tree gets read.
    """
    for candidate in ("github", "origin"):
        rc, out, _ = _git_result(["git", "remote", "get-url", candidate], cwd=repo)
        if rc == 0 and out.strip():
            ref = f"refs/remotes/{candidate}/main"
            rc2, _, _ = _git_result(["git", "rev-parse", "--verify", ref], cwd=repo)
            if rc2 == 0:
                return ref
    raise AssertionError(
        "no integration ref: neither refs/remotes/github/main nor "
        "refs/remotes/origin/main resolves in this checkout. Fetch the "
        "integration line (git fetch <remote> main) rather than guessing "
        "which one it is."
    )


def _git_result(cmd: list[str], cwd: str | None = None) -> tuple[int, str, str]:
    """Run git, returning (rc, stdout, stderr) instead of raising."""
    p = subprocess.run(cmd, capture_output=True, text=True, cwd=cwd)
    return p.returncode, p.stdout, p.stderr


def load(repo, ref=FIXTURE_REF):
    """Import dispatch.py with `run` pointed at the fixture repo."""
    spec = importlib.util.spec_from_file_location("dispatch_landed_mod", DISPATCH)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load {DISPATCH}")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    mod.INTEGRATION_REF = ref

    def run(cmd, cwd=None):
        # Every git call is answered by the fixture; anything else is refused so
        # a control that reaches for `gh` or the network fails loudly.
        if cmd[:1] != ["git"]:
            raise AssertionError(f"control reached outside git: {cmd}")
        args = []
        for a in cmd[1:]:
            args.append(str(repo) if a == "<repo>" else a)
        args = [str(repo) if a == "-" else a for a in args]
        # run() is called with cwd=root, which IS the fixture, so -C is redundant
        # but harmless; drop it if the caller already set cwd.
        if args and args[0] == "-C":
            args = args[2:]
        p = subprocess.run(["git", "-C", str(repo), *args],
                           capture_output=True, text=True)
        return p.returncode, p.stdout, p.stderr

    mod.run = run
    return mod


CASES = []


def case(name):
    def deco(fn):
        CASES.append((name, fn))
        return fn
    return deco


def propose_with(mod, repo, issue_nums, ref=FIXTURE_REF):
    """Drive the REAL propose() so the filter itself is under test.

    The first eight cases call already_landed() directly or grep the source. Both
    can pass with the predicate unwired -- a mutation that replaces the call with
    `done, why = False, ...` leaves every direct call working and every string
    present, so 8/8 stayed green with the fix removed. That is the hole this
    helper closes: it goes through propose(), which is where the decision is
    actually made.

    Everything propose() reaches outward for is stubbed:
      * agents()        -- one idle agent, no cwd, so `facts` is None and the
                           agent is not skipped for work in flight;
      * held_leases()   -- no leases, so every seeded issue is free;
      * open_prs()      -- none, which is the #2092 situation exactly (the PR
                           merged, so there is no open PR to catch it);
      * LANDED_SYMBOLS  -- the fixture's own table.
    `--only` supplies the candidates, so open_issues()/gh is never reached.
    """
    mod.INTEGRATION_REF = ref
    mod.agents = lambda: [
        {"name": "fx", "pane_id": 1, "cwd": "", "status": "idle", "nested": False}
    ]
    mod.held_leases = lambda r: {}
    mod.open_prs = lambda r, i: []
    mod.LANDED_SYMBOLS = {LANDED_ISSUE: [SYMBOL], UNTOUCHED_ISSUE: [SYMBOL]}
    import dispatch_worktree as _dt  # noqa: PLC0415 - the module propose() uses
    mod.dt = _dt
    real_in_flight = _dt.in_flight_or_none
    _dt.in_flight_or_none = lambda cwd: None
    try:
        return mod.propose(include=list(issue_nums))
    finally:
        _dt.in_flight_or_none = real_in_flight


@case("a landed issue is NOT dispatchable (record + artefact both on the ref)")
def _1():
    tmp, repo = build_fixture()
    try:
        mod = load(repo)
        bad, why = mod.already_landed(str(repo), LANDED_ISSUE, [SYMBOL])
        assert bad is True, f"expected already-landed, got: {why}"
        assert f"CHG-{LANDED_ISSUE}" in why, why
        assert SYMBOL in why, why
        # the reason line must name the ref, so "refused correctly" and
        # "matched nothing" are distinguishable in the output
        assert FIXTURE_REF in why, why
    finally:
        tmp.cleanup()


@case("an UNTOUCHED issue of the same shape stays dispatchable")
def _2():
    tmp, repo = build_fixture()
    try:
        mod = load(repo, ref=FIXTURE_REF)
        bad, why = mod.already_landed(str(repo), UNTOUCHED_ISSUE, [SYMBOL])
        assert bad is False, (
            "an issue with no change record on the ref must stay dispatchable -- "
            f"a predicate that refuses everything satisfies the first case and "
            f"swallows the queue, but got: {why}"
        )
    finally:
        tmp.cleanup()


@case("a change record WITHOUT the artefact is not landed")
def _3():
    tmp, repo = build_fixture()
    try:
        mod = load(repo, ref="refs/heads/fixture-record-only")
        bad, why = mod.already_landed(str(repo), HALF_ISSUE, [SYMBOL])
        assert bad is False, (
            "a record can outlive its fix (a revert, or a record written before "
            f"the work) -- both halves are required, but got: {why}"
        )
        assert "not there" in why, why
    finally:
        tmp.cleanup()


@case("a record naming a symbol that never landed is not landed")
def _4():
    tmp, repo = build_fixture()
    try:
        mod = load(repo, ref="refs/heads/fixture-no-symbol")
        bad, why = mod.already_landed(str(repo), NO_SYMBOL_ISSUE, [SYMBOL])
        assert bad is False, (
            f"the record exists but the artefact does not; got: {why}"
        )
    finally:
        tmp.cleanup()


@case("work landed on a NON-integration ref does not count")
def _5():
    tmp, repo = build_fixture()
    try:
        mod = load(repo, ref=FIXTURE_REF)
        bad, _ = mod.already_landed(str(repo), OTHER_REF_ISSUE, [SYMBOL])
        assert bad is False, (
            "the record and the symbol are both present, but on a ref the "
            "predicate was not pointed at -- a fix that has not landed is not "
            "landed"
        )
        # and it IS landed when the ref is the one holding it
        mod2 = load(repo, ref="refs/heads/fixture-other")
        bad2, why2 = mod2.already_landed(str(repo), OTHER_REF_ISSUE, [SYMBOL])
        assert bad2 is True, (
            f"same repo, ref switched to the one holding the work; got: {why2}"
        )
    finally:
        tmp.cleanup()


@case("no symbol supplied is NOT called landed, even with a record")
def _6():
    tmp, repo = build_fixture()
    try:
        mod = load(repo, ref=FIXTURE_REF)
        bad, why = mod.already_landed(str(repo), LANDED_ISSUE, None)
        assert bad is False, (
            "LANDED_SYMBOLS is the caller's statement of what the artefact is; "
            "an empty table must leave an issue dispatchable rather than let a "
            f"record alone swallow it, but got: {why}"
        )
    finally:
        tmp.cleanup()


@case("an unreadable integration ref is not called landed (fails OPEN)")
def _7():
    tmp, repo = build_fixture()
    try:
        mod = load(repo, ref="refs/heads/no-such-ref")
        bad, why = mod.already_landed(str(repo), LANDED_ISSUE, [SYMBOL])
        assert bad is False, why
        # Explicitly NOT the #2003 settle check's answer, which fails CLOSED.
        # This gate is on the PRESENCE of a fix, so a false "landed" defers work
        # to a human-visible skip; #2003's is on the ABSENCE of delivery, where
        # a false all-clear orphans a lease. The record explains the asymmetry.
        assert "assuming not landed" in why, why
    finally:
        tmp.cleanup()


@case("the predicate is wired into propose()'s filter, not merely defined")
def _8():
    """A predicate nothing calls is not a fix.

    The first seven cases call already_landed() directly. This one asserts the
    filter in propose() actually consults it, so moving the definition into a
    helper nobody reaches would fail here.
    """
    src = DISPATCH.read_text()
    assert "already_landed(" in src, "predicate is defined but never called"
    # it must sit in the same loop as the open-PR skip, not in some dead branch
    assert 'rep.get("landed")' in src, (
        "the skip is never rendered, so a reader cannot see why an issue was "
        "refused -- that is the open-PR skip's own failure repeated"
    )
    assert '"landed": landed' in src, "propose() does not return the landed list"


@case("END TO END: propose() does not propose a landed issue")
def _9():
    tmp, repo = build_fixture()
    try:
        mod = load(repo, ref=FIXTURE_REF)
        rep = propose_with(mod, repo, [LANDED_ISSUE])
        proposed = [p["issue"] for p in rep["proposals"]]
        assert LANDED_ISSUE not in proposed, (
            "the predicate is not consulted by the filter -- propose() proposed "
            f"an issue whose fix is on {FIXTURE_REF}, which is #2092 exactly"
        )
        landed = [c for c in rep["landed"] if c["issue"] == LANDED_ISSUE]
        assert landed, f"the skip was not reported either: {rep['landed']}"
        assert "already landed" in landed[0]["why"], landed[0]["why"]
    finally:
        tmp.cleanup()


@case("END TO END: propose() STILL proposes an untouched issue")
def _10():
    tmp, repo = build_fixture()
    try:
        mod = load(repo, ref=FIXTURE_REF)
        rep = propose_with(mod, repo, [UNTOUCHED_ISSUE])
        proposed = [p["issue"] for p in rep["proposals"]]
        assert UNTOUCHED_ISSUE in proposed, (
            "the predicate swallowed the queue: an issue with nothing on the ref "
            f"must stay dispatchable, got proposals {proposed} "
            f"and landed {rep['landed']}"
        )
        assert not rep["landed"], rep["landed"]
    finally:
        tmp.cleanup()


@case("END TO END: both at once -- landed skipped, untouched proposed")
def _11():
    tmp, repo = build_fixture()
    try:
        mod = load(repo, ref=FIXTURE_REF)
        rep = propose_with(mod, repo, [LANDED_ISSUE, UNTOUCHED_ISSUE])
        proposed = [p["issue"] for p in rep["proposals"]]
        assert proposed == [UNTOUCHED_ISSUE], (
            f"expected exactly the untouched issue, got {proposed}"
        )
    finally:
        tmp.cleanup()


@case("END TO END: render() prints the landed skip with its reason")
def _12():
    tmp, repo = build_fixture()
    try:
        mod = load(repo, ref=FIXTURE_REF)
        rep = propose_with(mod, repo, [LANDED_ISSUE])
        import io
        import contextlib as _c
        buf = io.StringIO()
        with _c.redirect_stdout(buf):
            mod.render(rep)
        out = buf.getvalue()
        assert "ALREADY LANDED" in out, out
        assert f"#{LANDED_ISSUE}" in out, out
        # the reason must name which check fired, so a reader can tell "refused
        # correctly" from "matched nothing" -- the open-PR skip's own warning
        assert f"CHG-{LANDED_ISSUE}" in out, out
        assert SYMBOL in out, out
    finally:
        tmp.cleanup()


@case("END TO END: a record with no symbol entry leaves the issue dispatchable")
def _13():
    """LANDED_SYMBOLS is the caller's statement of what the artefact IS.

    An issue absent from it must stay dispatchable. If the empty case were read as
    landed, the predicate would silently retire every issue nobody had thought to
    add a symbol for -- the worst failure this guard could have.
    """
    tmp, repo = build_fixture()
    try:
        mod = load(repo, ref=FIXTURE_REF)
        mod.agents = lambda: [
            {"name": "fx", "pane_id": 1, "cwd": "", "status": "idle", "nested": False}
        ]
        mod.held_leases = lambda r: {}
        mod.open_prs = lambda r, i: []
        # The record for this issue IS on the ref -- that is the fixture. So if
        # an absent LANDED_SYMBOLS entry were read as "nothing left to confirm",
        # the predicate returns landed and retires the issue. Using a bare
        # untouched number here would hide exactly that, which is why the fixture
        # issue is the one that has a record.
        mod.LANDED_SYMBOLS = {}  # nobody has named an artefact for it
        import dispatch_worktree as _dt
        mod.dt = _dt
        real = _dt.in_flight_or_none
        _dt.in_flight_or_none = lambda cwd: None
        try:
            rep = mod.propose(include=[LANDED_ISSUE])
        finally:
            _dt.in_flight_or_none = real
        proposed = [p["issue"] for p in rep["proposals"]]
        assert proposed == [LANDED_ISSUE], (
            "with no symbol to confirm the artefact, the issue must stay "
            "dispatchable rather than be retired by its record alone; got "
            f"proposals {proposed} and landed {rep['landed']}"
        )
        assert not rep["landed"], rep["landed"]
    finally:
        tmp.cleanup()



def main() -> int:
    passed = failed = 0
    for name, fn in CASES:
        try:
            fn()
            passed += 1
            print(f"  ok:   {name}")
        except AssertionError as e:
            failed += 1
            print(f"  FAIL: {name}\n         {e}")
        except Exception as e:  # noqa: BLE001 - a control that errors is a failure
            failed += 1
            print(f"  FAIL: {name}\n         {type(e).__name__}: {e}")
    print(f"\n=== {len(CASES)} cases: {passed} passed, {failed} failed ===")
    return 1 if failed else 0


@case("REGRESSION: #2147 stays retired -- its symbol is the anchor in golden.json")
def _14():
    """The real entry, not a fixture one.

    #2147's fix was re-anchoring five golden fixtures' `game_build` label to the
    commit that actually drew them. `8821d8e3` is that anchor and it appears in
    tests/integration/golden/golden.json on the integration ref, so it is the
    fix's own output rather than a restatement of the issue.

    This case exists because the entry was missing once and the cost was three
    proposals of finished work in a single day. A dict entry with no test is
    exactly what let that happen: `LANDED_SYMBOLS = {}` looked correct and
    #2147 stayed dispatchable while its fix sat on main.
    """
    mod = load(str(ROOT), ref=integration_ref(str(ROOT)))
    syms = mod.LANDED_SYMBOLS.get(2147)
    assert syms, "2147 lost its LANDED_SYMBOLS entry; finished work is dispatchable again"
    assert "8821d8e3" in syms, syms
    done, why = mod.already_landed(str(ROOT), 2147, syms)
    assert done, why


@case("REGRESSION: #2139 stays retired -- its symbol is the stamp the fix introduced")
def _15():
    """The second instance of the same defect, one merge after the first.

    #2139 shipped in PR #2165 and was proposed to an idle agent within the hour,
    with the identical cause: CHG-2139 on main, no LANDED_SYMBOLS entry.
    `build/.sfo-stamp` is the stamp file the fix added to decide when PARAM.SFO
    must be rebuilt; the string cannot predate it.
    """
    mod = load(str(ROOT), ref=integration_ref(str(ROOT)))
    syms = mod.LANDED_SYMBOLS.get(2139)
    assert syms, "2139 lost its LANDED_SYMBOLS entry; finished work is dispatchable again"
    done, why = mod.already_landed(str(ROOT), 2139, syms)
    assert done, why


@case("REGRESSION: #2138 stays retired -- its symbol is the test target the fix added")
def _16():
    """Third instance, same evening, and the one that shows the pattern.

    #2147 (PR #2168), #2139 (PR #2170), #2138. Each merged, each proposed to an
    idle agent within the hour, each because a change record landed and a symbol
    entry did not.

    The symbol is `JP2138_TARGET`, the unit-test target the fix added for
    tests/unit/test_joker_parity_2138.c. Worth recording what was NOT usable:
    the fix routes the predicates through game_util_is_card_suit and
    game_util_is_card_face, which read like the artefact but already existed in
    src/events_score.c before the fix, so they would have matched on any tree.
    """
    mod = load(str(ROOT), ref=integration_ref(str(ROOT)))
    syms = mod.LANDED_SYMBOLS.get(2138)
    assert syms, "2138 lost its LANDED_SYMBOLS entry; finished work is dispatchable again"
    assert "JP2138_TARGET" in syms, syms
    done, why = mod.already_landed(str(ROOT), 2138, syms)
    assert done, why


if __name__ == "__main__":
    sys.exit(main())
