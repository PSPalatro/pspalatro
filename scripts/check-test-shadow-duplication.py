#!/usr/bin/env python3
"""Reject production functions re-implemented inside the host test suite (#2317).

A host suite may not re-state a production function: the moment the two bodies
agree, the test is asserting against a copy, and a change to the real function
cannot fail it. That is the R-4 cluster (#2284/#2288/#2290/#2296/#2298/#2299/
#2302): tests kept passing after the code they claimed to cover had moved on.
The reachability check (#1288) asks whether a module can be LINKED from a host
test; it cannot see that the suite linked nothing and restated the behaviour
instead. This is the missing half.

WHAT IT COMPARES — function definitions only

Every function definition in `tests/unit/*.c` is compared against every function
definition in `src/**/*.c`. Comments and string/char literals are blanked before
parsing (a quoted `{` must not open a body), and bodies are compared with runs of
whitespace collapsed to one space, so indentation and line breaks do not hide a
copy.

Two rules, because a copy can keep the name or shed it:

  A. SAME name and SAME normalised body           — a verbatim copy.
  B. SAME normalised body, a DIFFERENT name, and the body is at least
     RENAMED_MIN_CHARS characters                   — a renamed copy, which is
     still the same function wearing a test name (the #2296 `bg_tune_felt`
     mirror of `bg_tune_for_state` was this shape).

Rule B carries a size floor on purpose: private helpers that happen to be one
line long (`return NULL;`, an empty stub) collide by accident and are seams, not
shadows. The floor is high enough that a coincidental match is implausible.

THE BASELINE, AND WHY IT IS NOT A LOOPHOLE

Some copies cannot be removed without doing production surgery this issue
explicitly does not own (#2324): a one-line accessor copied into a suite whose
link set deliberately excludes the whole UI core, for instance. Those are listed
in `tests/unit/shadow-duplication-baseline.txt`, each with a reason, and the
file is SHRINK-ONLY: the check fails in BOTH directions —

  * a duplicate that is not listed        -> a new shadow copy, fix it;
  * a listed entry that is no longer a
    duplicate (the copy was removed or
    changed)                              -> stale debt, delete the row.

The second direction is what stops the baseline drifting into a description of
nothing, the failure the reachability baseline paid for in #2124.

Exit codes: 0 = tree and baseline agree · 1 = a shadow copy or stale entry ·
2 = usage or IO error.
"""

from __future__ import annotations

import argparse
import re
import shutil
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
TESTS = REPO / "tests" / "unit"
BASELINE = TESTS / "shadow-duplication-baseline.txt"
#: Rule B's floor: only a body this long is too big to collide by accident.
RENAMED_MIN_CHARS = 120

#: A function definition is `name(...) {`. This finds the name for reporting;
#: body capture is brace-matched in `_scan`, which is what actually decides.
NAME_BEFORE_PAREN_RE = re.compile(r"([A-Za-z_]\w*)\s*\(")


def rel(path: Path, repo: Path) -> str:
    try:
        return str(path.resolve().relative_to(repo.resolve()))
    except ValueError:
        return str(path)


def blank_comments_and_literals(text: str) -> str:
    """Replace comments and string/char literals with spaces, keeping newlines.

    Newlines matter: a definition's line number is counted on the original text,
    and the parser must not be fooled by a `{` inside `"..."` or `/* ... */`.
    """
    out: list[str] = []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c == "/" and i + 1 < n and text[i + 1] == "/":
            j = text.find("\n", i)
            j = n if j == -1 else j
            out.append(" " * (j - i))
            i = j
        elif c == "/" and i + 1 < n and text[i + 1] == "*":
            j = text.find("*/", i + 2)
            j = n if j == -1 else j + 2
            out.append("".join("\n" if ch == "\n" else " " for ch in text[i:j]))
            i = j
        elif c in "\"'":
            quote = c
            j = i + 1
            while j < n:
                if text[j] == "\\":
                    j += 2
                    continue
                if text[j] == quote:
                    j += 1
                    break
                j += 1
            out.append("".join("\n" if ch == "\n" else " " for ch in text[i:j]))
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


@dataclass(frozen=True)
class Func:
    name: str
    body: str          # normalized, whitespace-collapsed
    line: int          # 1-based line of the opening brace


def functions_in(path: Path) -> list[Func]:
    """Top-level definitions in `path`, or [] when the file cannot be read."""
    try:
        raw = path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return []
    clean = blank_comments_and_literals(raw)
    funcs: list[Func] = []
    depth = 0
    i, n = 0, len(clean)
    while i < n:
        c = clean[i]
        if c == "{":
            if depth == 0:
                # A top-level `{` opens a function body only when the last
                # significant character is `)`. `= {` is an initializer, `struct
                # X {` is a type, both of which live at depth 0 too.
                k = i - 1
                while k >= 0 and clean[k] in " \t\r\n":
                    k -= 1
                if k >= 0 and clean[k] == ")":
                    d = 0
                    j = i
                    while j < n:
                        if clean[j] == "{":
                            d += 1
                        elif clean[j] == "}":
                            d -= 1
                            if d == 0:
                                break
                        j += 1
                    pre = clean[:i]
                    matches = list(NAME_BEFORE_PAREN_RE.finditer(pre))
                    name = matches[-1].group(1) if matches else "?"
                    body = re.sub(r"\s+", " ", raw[i:j + 1]).strip()
                    funcs.append(Func(name=name, body=body, line=raw[:i].count("\n") + 1))
                    i = j + 1
                    depth = 0
                    continue
            depth += 1
        elif c == "}":
            depth = max(0, depth - 1)
        i += 1
    return funcs


@dataclass(frozen=True)
class Duplicate:
    test: str          # repo-relative test path
    test_line: int
    test_name: str
    src: str           # repo-relative production path
    src_line: int
    src_name: str
    body_len: int
    rule: str          # "verbatim" | "renamed"

    @property
    def key(self) -> str:
        return f"{self.test}::{self.test_name}"

    def describe(self) -> str:
        return (f"{self.test}:{self.test_line} {self.test_name}()  ==  "
                f"{self.src}:{self.src_line} {self.src_name}()  [{self.rule}]")


def find_duplicates(repo: Path) -> list[Duplicate]:
    src_root = repo / "src"
    tests_root = repo / "tests" / "unit"
    if not tests_root.is_dir():
        return []

    by_body: dict[str, list[tuple[Func, Path]]] = {}
    by_name_body: dict[tuple[str, str], list[tuple[Func, Path]]] = {}
    for src_file in sorted(src_root.rglob("*.c")):
        for f in functions_in(src_file):
            by_body.setdefault(f.body, []).append((f, src_file))
            by_name_body.setdefault((f.name, f.body), []).append((f, src_file))

    dups: list[Duplicate] = []
    for test_file in sorted(tests_root.glob("*.c")):
        for tf in functions_in(test_file):
            verbatim = by_name_body.get((tf.name, tf.body))
            if verbatim:
                for sf, src_file in verbatim:
                    dups.append(Duplicate(rel(test_file, repo), tf.line, tf.name,
                                          rel(src_file, repo), sf.line, sf.name,
                                          len(tf.body), "verbatim"))
                continue
            if len(tf.body) >= RENAMED_MIN_CHARS:
                for sf, src_file in by_body.get(tf.body, []):
                    dups.append(Duplicate(rel(test_file, repo), tf.line, tf.name,
                                          rel(src_file, repo), sf.line, sf.name,
                                          len(tf.body), "renamed"))
    return dups


def load_baseline(path: Path) -> dict[str, str]:
    """`tests/unit/foo.c::name` -> the reason text after the key (may be empty)."""
    if not path.exists():
        return {}
    out: dict[str, str] = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split(None, 1)
        key = parts[0]
        reason = parts[1].lstrip("-—# \t").strip() if len(parts) > 1 else ""
        out[key] = reason
    return out


def evaluate(repo: Path, baseline_path: Path) -> tuple[int, list[str]]:
    """Return (exit code, human-readable problems). No printing, so the
    self-test can drive it against fixtures."""
    dups = find_duplicates(repo)
    baseline = load_baseline(baseline_path)
    problems: list[str] = []
    matched: set[str] = set()

    for d in dups:
        if d.key in baseline:
            matched.add(d.key)
            continue
        problems.append(
            f"shadow copy not in the baseline: {d.describe()}\n"
            f"     link the real module (see tests/unit/Makefile) or, if it cannot be "
            f"linked, add\n     `{d.key}  # reason` to {rel(baseline_path, repo)}."
        )

    for key in sorted(baseline):
        if key not in matched:
            problems.append(
                f"stale baseline entry: {key}\n"
                f"     it no longer names a copy — delete its row from {rel(baseline_path, repo)}."
            )
    return (1 if problems else 0), problems


def write_baseline(repo: Path, baseline_path: Path) -> None:
    """Rewrite the file from the current tree, preserving any existing reason."""
    existing = load_baseline(baseline_path)
    keys: list[str] = []
    seen: set[str] = set()
    for d in find_duplicates(repo):
        if d.key not in seen:
            seen.add(d.key)
            keys.append(d.key)
    header = (
        "# Function copies retained in tests/unit (#2317). SHRINK-ONLY.\n"
        "#\n"
        "# Each row is `<tests path>::<function>  # why it is not linked instead`.\n"
        "# scripts/check-test-shadow-duplication.py fails when a copy is NOT listed\n"
        "# and when a listed copy no longer exists, so a row is cleared by removing the\n"
        "# copy, never by leaving the row behind.\n"
        "#\n"
        "# Regenerate keys with --update (reasons are preserved).\n"
    )
    lines = [header]
    for k in keys:
        reason = existing.get(k, "TODO: justify, or link the real module instead")
        lines.append(f"{k}  # {reason}\n")
    baseline_path.write_text("".join(lines), encoding="utf-8")


# ── self-test ────────────────────────────────────────────────────────────────

FIXTURE_SRC = """\
int prod_thing(int x) {
    if (x > 0) {
        return x * 2;
    }
    return 0;
}

int long_prod(int x) {
    int total = 0;
    for (int i = 0; i < x; i++) {
        total += i * i + 3 * i + 7;
        if (total > 100000) {
            total = 100000;
        }
    }
    return total;
}

int short_prod(int x) {
    return x + 1;
}
"""

FIXTURE_TEST_COPY = """\
#include "global.h"

int prod_thing(int x) {
    if (x > 0) {
        return x * 2;
    }
    return 0;
}

int main(void) { return 0; }
"""

# A renamed copy of long_prod: the name differs, the body does not. Only rule B
# (same body, different name, >= RENAMED_MIN_CHARS) can catch this.
FIXTURE_TEST_RENAMED = """\
#include "global.h"

int copied_long(int x) {
    int total = 0;
    for (int i = 0; i < x; i++) {
        total += i * i + 3 * i + 7;
        if (total > 100000) {
            total = 100000;
        }
    }
    return total;
}

int main(void) { return 0; }
"""

# A renamed copy whose body is BELOW the floor: a coincidental one-liner, which
# rule B deliberately leaves alone (it is a seam, not a shadow).
FIXTURE_TEST_SHORT_RENAMED = """\
#include "global.h"

int short_renamed(int x) {
    return x + 1;
}

int main(void) { return 0; }
"""

FIXTURE_TEST_CLEAN = """\
#include "global.h"

int main(void) { return 0; }
"""


def _fixture(root: Path, test_body: str, baseline: str | None) -> tuple[Path, Path]:
    (root / "src").mkdir(parents=True)
    (root / "tests" / "unit").mkdir(parents=True)
    (root / "src" / "prod.c").write_text(FIXTURE_SRC, encoding="utf-8")
    (root / "tests" / "unit" / "test_prod.c").write_text(test_body, encoding="utf-8")
    baseline_path = root / "tests" / "unit" / "shadow-duplication-baseline.txt"
    if baseline is not None:
        baseline_path.write_text(baseline, encoding="utf-8")
    return root, baseline_path


def selftest() -> int:
    print("check-test-shadow-duplication: self-test")
    failures = 0
    tmp = Path(tempfile.mkdtemp(prefix="shadow-dup-selftest-"))
    try:
        # 1. a seeded duplicate with an empty baseline FAILS (red).
        root, bl = _fixture(tmp / "seeded", FIXTURE_TEST_COPY, "# nothing listed\n")
        rc, problems = evaluate(root, bl)
        if rc != 0 and problems and "prod_thing" in problems[0]:
            print("  ok   seeded duplicate fails (exit 1, names prod_thing)")
        else:
            failures += 1
            print(f"  FAIL seeded duplicate did not fail: rc={rc} problems={problems}")

        # 2. the same tree with the copy listed PASSES (green) — proves the
        #    baseline is a real path and the check is not simply always-red.
        root, bl = _fixture(tmp / "listed_copy", FIXTURE_TEST_COPY,
                            "tests/unit/test_prod.c::prod_thing  # exercised by the fixture\n")
        rc, problems = evaluate(root, bl)
        if rc == 0 and not problems:
            print("  ok   listed copy passes (exit 0)")
        else:
            failures += 1
            print(f"  FAIL listed copy did not pass: rc={rc} problems={problems}")

        # 3. a clean tree with an empty baseline PASSES.
        root, bl = _fixture(tmp / "clean", FIXTURE_TEST_CLEAN, "# nothing listed\n")
        rc, problems = evaluate(root, bl)
        if rc == 0 and not problems:
            print("  ok   clean tree passes (exit 0)")
        else:
            failures += 1
            print(f"  FAIL clean tree did not pass: rc={rc} problems={problems}")

        # 4. a stale baseline row (copy removed) FAILS — the shrink-only rule.
        root, bl = _fixture(tmp / "stale", FIXTURE_TEST_CLEAN,
                            "tests/unit/test_prod.c::prod_thing  # copy since deleted\n")
        rc, problems = evaluate(root, bl)
        if rc != 0 and problems and "stale" in problems[0]:
            print("  ok   stale baseline row fails (exit 1)")
        else:
            failures += 1
            print(f"  FAIL stale baseline row did not fail: rc={rc} problems={problems}")

        # 5. a RENAMED copy above the size floor FAILS (rule B).
        root, bl = _fixture(tmp / "renamed", FIXTURE_TEST_RENAMED, "# nothing listed\n")
        rc, problems = evaluate(root, bl)
        if rc != 0 and problems and "renamed" in problems[0]:
            print("  ok   renamed copy above the floor fails (exit 1)")
        else:
            failures += 1
            print(f"  FAIL renamed copy did not fail: rc={rc} problems={problems}")

        # 6. a renamed copy BELOW the floor is left alone — the size floor is the
        #    line between a shadow and a coincidental one-line seam.
        root, bl = _fixture(tmp / "short", FIXTURE_TEST_SHORT_RENAMED, "# nothing listed\n")
        rc, problems = evaluate(root, bl)
        if rc == 0 and not problems:
            print("  ok   short renamed body passes (exit 0, below floor)")
        else:
            failures += 1
            print(f"  FAIL short renamed body was flagged: rc={rc} problems={problems}")
    finally:
        shutil.rmtree(tmp, ignore_errors=True)

    if failures:
        print(f"check-test-shadow-duplication self-test: {failures} failure(s)")
        return 1
    print("check-test-shadow-duplication self-test: 6 passed")
    return 0


# ── entry point ─────────────────────────────────────────────────────────────

def main() -> int:
    ap = argparse.ArgumentParser(description="Reject src/ functions copied into tests/unit (#2317).")
    ap.add_argument("--selftest", action="store_true", help="drive the check against fixtures")
    ap.add_argument("--json", action="store_true", help="machine-readable summary on stdout")
    ap.add_argument("--update", action="store_true",
                    help="rewrite the baseline keys from the current tree (reasons preserved)")
    ap.add_argument("--quiet", action="store_true", help="only report problems")
    args = ap.parse_args()

    if args.selftest:
        return selftest()

    if not TESTS.is_dir():
        print(f"error: {rel(TESTS, REPO)} not found — run from a checkout", file=sys.stderr)
        return 2

    dups = find_duplicates(REPO)

    if args.update:
        write_baseline(REPO, BASELINE)
        noun = "copy" if len(dups) == 1 else "copies"
        print(f"baseline written: {rel(BASELINE, REPO)} ({len(dups)} {noun})")
        return 0

    if args.json:
        import json
        rc, problems = evaluate(REPO, BASELINE)
        print(json.dumps({
            "duplicates": [
                {"test": d.test, "test_line": d.test_line, "test_name": d.test_name,
                 "src": d.src, "src_line": d.src_line, "src_name": d.src_name,
                 "rule": d.rule, "body_len": d.body_len}
                for d in dups
            ],
            "baseline": rel(BASELINE, REPO),
            "problems": problems,
        }, indent=2))
        return rc

    rc, problems = evaluate(REPO, BASELINE)
    if not args.quiet:
        listed = len(load_baseline(BASELINE))
        print(f"=== test-shadow duplication: {len(dups)} copy(ies) of src functions in tests/unit, "
              f"{listed} listed in the baseline ===")
        for d in dups:
            print(f"    {d.describe()}")

    if problems:
        print(f"\n❌ {len(problems)} problem(s):")
        for p in problems:
            print(f"   {p}")
        return 1

    print("\n  ✅ no unlisted shadow copy; baseline and tree agree")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:  # never a silent pass
        print(f"error: {exc}", file=sys.stderr)
        sys.exit(2)
