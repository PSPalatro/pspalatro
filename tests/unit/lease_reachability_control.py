#!/usr/bin/env python3
"""Control test: the lease must refuse an already-landed issue, and must still
grant one for genuinely open work (#1990).

Run: python3 tests/unit/lease_reachability_control.py [path-to-issue_lease.py]
Exit: 0 = both directions hold, 1 = the duplicate-work bug is back.

THE BUG
On 2026-10-01, six seeded issues in a row reached an agent whose fix was already
on github/main. `issue-lease.sh claim` took a ref CAS and answered "is anyone
working this right now" — it never asked "is this already done". #1912 was the
one still open, so it was the one that cost a dispatch; the rest were closed
near-misses. Four of five is a rate, not bad luck.

WHY THIS IS A *CONTROL* AND NOT A UNIT TEST
Both directions are asserted, and that is the whole point:

  1. an issue whose fix is provably on the line  -> REFUSE (exit 3)
  2. a genuinely open issue                      -> GRANT (exit 0)

A test that only proved (1) would pass just as well against a claim that refused
everything. A test that only proved (2) would pass against today's code, which
refuses nothing. Only holding both at once says the gate discriminates.

The failing direction is verified by running this file against a deliberately
broken copy — see main() below, which builds the mutant and asserts it fails.

FAIL OPEN
Verified here too, because it is the failure mode that would be most damaging:
gh unavailable, unreadable issue, unresolvable ref. Every one of those must
still GRANT. #2002's lesson is that an input you cannot read must never read as
"yes, already done".
"""
import importlib.util
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parent.parent
LIB = REPO / "scripts" / "lib"

failures: list[str] = []


def check(cond: bool, what: str) -> None:
    print(f"  {'ok  ' if cond else 'FAIL'} {what}")
    if not cond:
        failures.append(what)


def load(path: pathlib.Path, name: str):
    """Import a module from a path, registered in sys.modules.

    The sys.modules entry is not optional: `@dataclass` resolves its own module
    through sys.modules when it inspects the annotations, and a module loaded
    without one raises AttributeError deep inside dataclasses rather than at the
    import. Registering it here is what makes dynamic imports of the shipped
    modules work at all.
    """
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:  # the file moved; say so plainly
        raise SystemExit(f"cannot import {path}")
    mod = importlib.util.module_from_spec(spec)
    sys.modules[name] = mod
    spec.loader.exec_module(mod)
    return mod


def build_fixture(tmp: pathlib.Path) -> tuple[pathlib.Path, str, str]:
    """A throwaway git repo with a mainline, a landed fix, and one open issue.

    Two commits on main: the first is the fix (with a real patch), the second
    moves main forward. The issue's body cites the FIRST commit's sha, which is
    an ancestor — so direction 1 must refuse.

    The open issue cites nothing and has no change record, so it must grant.
    """
    repo = tmp / "repo"
    (repo / "docs" / "changes").mkdir(parents=True)

    def run(*args):
        return subprocess.run(args, cwd=repo, capture_output=True, text=True, check=True)

    run("git", "init", "-q", "-b", "main")
    run("git", "config", "user.email", "t@example.com")
    run("git", "config", "user.name", "t")
    run("git", "config", "commit.gpgsign", "false")

    (repo / "a.c").write_text("int main(void){return 0;}\n")
    run("git", "add", "-A")
    run("git", "commit", "-q", "-m", "base")
    base = run("git", "rev-parse", "HEAD").stdout.strip()

    # The fix: a patch with actual content, so patch-id is meaningful.
    (repo / "a.c").write_text("int main(void){return 0;}\n/* fixed the thing */\n")
    run("git", "add", "-A")
    run("git", "commit", "-q", "-m", "fix(#4242): the fix")
    fix_sha = run("git", "rev-parse", "HEAD").stdout.strip()

    # A change record, addressed by ISSUE number rather than sha — the content
    # signal that survives a squash.
    (repo / "docs" / "changes" / "CHG-4242-the-fix.md").write_text("# CHG-4242-the-fix\n")
    (repo / "docs" / "changes" / "CHG-7777-other.md").write_text("# CHG-7777-other\n")
    run("git", "add", "-A")
    run("git", "commit", "-q", "-m", "record the fix")

    (repo / "b.c").write_text("int b;\n")
    run("git", "add", "-A")
    run("git", "commit", "-q", "-m", "unrelated later work")

    return repo, fix_sha, base


def run_claim(repo: pathlib.Path, issue: int, session: str = "agent-test",
              remote: str | None = None) -> tuple[int, str]:
    """Invoke the real cmd_claim in-process, capturing what it prints."""
    import io
    import contextlib

    mod = load(LIB / "issue_lease.py", "lease_under_test")
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        try:
            rc = mod.cmd_claim(str(repo), issue, session, 3600, remote)
        except Exception as exc:  # a crash is a failure, not a verdict
            return 99, f"{type(exc).__name__}: {exc}\n{buf.getvalue()}"
    return rc, buf.getvalue()


def main() -> int:
    target = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else (LIB / "issue_lease.py")

    tmp = pathlib.Path(tempfile.mkdtemp(prefix="lease-reach-"))
    try:
        repo, fix_sha, _base = build_fixture(tmp)

        # The check reads the issue body through gh. Stub it: gh must not be
        # reached for a network call in a control test, and the two issue
        # states are what we are modelling.
        stub = tmp / "bin"
        stub.mkdir()
        gh = stub / "gh"
        # Absolute interpreter path: this stub dir is prepended to PATH, so a
        # `#!/usr/bin/env python3` shebang would look for python3 in a PATH
        # whose first entry is this same stub dir — which has no python3. The
        # symptom is a gh that "cannot be run", which reads as gh missing and
        # sends the gate down its fail-open path for the wrong reason.
        gh.write_text(
            f"#!{sys.executable}\n"
            "import json, sys\n"
            "issue = [a for a in sys.argv if a.isdigit()]\n"
            "issue = issue[0] if issue else '0'\n"
            "FIX = %r\n"
            "if issue == '4242':\n"
            "    print(json.dumps({'body': 'Fixed in ' + FIX,\n"
            "                        'comments': [], 'state': 'OPEN'}))\n"
            "elif issue == '5555':\n"
            "    # cites a sha that does not resolve, and names no record\n"
            "    print(json.dumps({'body': 'Fixed in deadbeefdeadbeef',\n"
            "                        'comments': [], 'state': 'OPEN'}))\n"
            "else:\n"
            "    print(json.dumps({'body': 'no fix named here',\n"
            "                        'comments': [], 'state': 'OPEN'}))\n" % fix_sha
        )
        gh.chmod(0o755)
        os.environ["PATH"] = f"{stub}:{os.environ['PATH']}"
        os.environ["GIT_DIR"] = ".git"
        # The lease pushes its claim ref; there is no remote here, and a
        # transport failure must not be read as "someone else owns it".
        os.environ.pop("LEASE_REACHABILITY", None)

        # Point the module at the fixture repo by running the gate directly.
        mod = load(LIB / "fix_reachability.py", "fr")

        print("\n── reachability verdicts ──")
        v_landed = mod.reachability(str(repo), 4242, ref="main")
        check(v_landed.landed, "an issue whose fix is on the line reads LANDED")
        check("CHG-4242" in v_landed.detail or fix_sha[:10] in v_landed.detail,
              f"LANDED names the evidence ({v_landed.detail[:60]})")

        v_open = mod.reachability(str(repo), 5555, ref="main")
        check(not v_open.landed,
              f"an issue citing an unresolvable sha does NOT read landed ({v_open.status})")

        v_none = mod.reachability(str(repo), 9999, ref="main")
        check(v_none.status == "OPEN",
              f"an untouched issue reads OPEN, not LANDED ({v_none.status})")

        print("\n── fail open ──")
        v_bad = mod.reachability(str(repo), 4242, ref="refs/heads/does-not-exist")
        check(not v_bad.landed,
              f"an unresolvable ref never reads landed ({v_bad.status})")

        # gh missing, with git still reachable — removing the whole PATH would
        # take git with it and prove nothing about gh.
        stub_gh = stub / "gh"
        saved_gh = stub_gh.read_text()
        stub_gh.unlink()
        v_nogh = mod.reachability(str(repo), 4242, ref="main")
        # Restore mode as well as content: write_text() alone creates the file
        # 0o644, and an unexecutable stub makes the real gh answer instead — which
        # is how this silently tested the wrong thing the first time.
        stub_gh.write_text(saved_gh)
        stub_gh.chmod(0o755)
        check(not v_nogh.landed,
              f"no gh available never reads landed ({v_nogh.status}) — #2002's lesson")
        check(v_nogh.status == "UNKNOWN",
              f"no gh reads UNKNOWN, not OPEN ({v_nogh.status})")

        print("\n── the claim path, both directions ──")

        # The lease pushes a ref; stub the push by claiming into a bare remote.
        remote = tmp / "remote.git"
        subprocess.run(["git", "init", "-q", "--bare", str(remote)], check=True)
        subprocess.run(["git", "remote", "add", "origin", str(remote)],
                       cwd=repo, check=True)
        subprocess.run(["git", "push", "-q", "origin", "main:main"],
                       cwd=repo, check=True)

        # The claim path resolves the DEFAULT ref (github/main), which is a
        # remote-tracking refname. Without a real one the gate fails open —
        # correctly, but it would make the control vacuous. The remote is named
        # github so `github/main` exists and the refusal path is the one under
        # test rather than the fail-open path.
        subprocess.run(["git", "remote", "rename", "origin", "github"],
                       cwd=repo, check=True)

        lease = load(target, "lease_mut")

        import contextlib
        import io

        def claim(issue: int):
            buf = io.StringIO()
            with contextlib.redirect_stdout(buf):
                try:
                    rc = lease.cmd_claim(str(repo), issue, "agent-test", 3600, "github")
                except Exception as exc:
                    return 99, f"{type(exc).__name__}: {exc}"
            return rc, buf.getvalue()

        rc_solved, out_solved = claim(4242)
        if rc_solved != lease.EXIT_ALREADY_LANDED:
            print("  --- claim output ---")
            for line in out_solved.splitlines():
                print(f"  | {line}")
        check(rc_solved == lease.EXIT_ALREADY_LANDED,
              f"claiming an already-landed issue REFUSES (rc={rc_solved}, want "
              f"{lease.EXIT_ALREADY_LANDED})")
        check("SOLVED" in out_solved,
              "the refusal says the work is already done, not that someone holds it")

        rc_open, out_open = claim(7778)
        check(rc_open == 0,
              f"claiming a genuinely open issue still GRANTS (rc={rc_open})")
        check("OK: issue" in out_open, "the grant path is unchanged")

        # And the escape hatch: an operator who knows better must be able to say so.
        os.environ["LEASE_REACHABILITY"] = "0"
        rc_override, _ = claim(4243)
        check(rc_override == 0,
              f"LEASE_REACHABILITY=0 overrides the gate (rc={rc_override})")
        os.environ.pop("LEASE_REACHABILITY", None)

        print("\n── the mutant: with the gate removed, direction 1 must fail ──")
        mutant = tmp / "lease_no_gate.py"
        src = (LIB / "issue_lease.py").read_text()
        src = src.replace("if verdict.landed:", "if False and verdict.landed:")
        mutant.write_text(src)
        lease_mut = load(mutant, "lease_no_gate")
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            try:
                rc_mut = lease_mut.cmd_claim(str(repo), 4242, "agent-test2", 3600, "github")
            except Exception:
                rc_mut = 99
        check(rc_mut != lease_mut.EXIT_ALREADY_LANDED,
              f"the no-gate mutant does NOT refuse (rc={rc_mut}) — so direction 1 has teeth")

    finally:
        shutil.rmtree(tmp, ignore_errors=True)

    print()
    if failures:
        print(f"FAIL: {len(failures)} check(s)")
        for f in failures:
            print(f"  · {f}")
        return 1
    print("OK: lease refuses solved work and grants open work")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())