#!/usr/bin/env python3
"""Control for check_roadmap_closed_counts.py (#2123).

Each arm mutates a ROADMAP, never the checker, so no arm can pass by
construction.

ARMS
    positive   the corrected roadmaps pass.
    M1         v1.6 claims v1.5 closed 35/35 again — the exact defect #2123
               filed. Must fail. This is the cross-document arm: the wrong
               number lived in one roadmap about ANOTHER roadmap's work, which
               is why a check that only inspected a document's own table would
               never have seen it.
    M2         v1.5 claims a total its own 34-row table contradicts. Must fail —
               the within-document arm.
    M3         v1.6's own 23/24 is replaced by a total its 24-row table
               contradicts. Must fail.
    M4         false-positive guard: a document carrying unrelated "n/n" text
               (a version string, a ratio in prose) must still PASS. Without
               this arm the check would be "correct" while refusing every real
               roadmap, which is how a checker gets disabled rather than fixed.

M4 matters as much as M1: the first implementation of this check flagged
"8888/4444" from a version line and every ratio in the file, and would have
failed on a perfectly correct document.
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
CHECK = os.path.join(REPO, "scripts", "check_roadmap_closed_counts.py")
V15 = os.path.join("docs", "roadmaps", "v1.5.md")
V16 = os.path.join("docs", "roadmaps", "v1.6.md")
STATUS = os.path.join("docs", "STATUS.md")

results = []


def check(name, ok, detail=""):
    results.append((name, ok))
    print(("  ok   " if ok else "  FAIL ") + name + (f"  — {detail}" if detail and not ok else ""))


def sandbox():
    d = tempfile.mkdtemp(prefix="roadctl-")
    for rel in (V15, V16, STATUS):
        dst = os.path.join(d, rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy(os.path.join(REPO, rel), dst)
    os.makedirs(os.path.join(d, "scripts"), exist_ok=True)
    shutil.copy(CHECK, os.path.join(d, "scripts", "check_roadmap_closed_counts.py"))
    return d


def run(d):
    r = subprocess.run(
        [sys.executable, os.path.join(d, "scripts", "check_roadmap_closed_counts.py")],
        capture_output=True, text=True,
    )
    return r.returncode, r.stdout + r.stderr


def edit(d, rel, fn):
    p = os.path.join(d, rel)
    s = open(p, encoding="utf-8").read()
    s2 = fn(s)
    assert s2 != s, "mutation changed nothing — the arm would pass vacuously"
    open(p, "w", encoding="utf-8").write(s2)


def main():
    print("control: check_roadmap_closed_counts.py (#2123)")

    # positive
    d = sandbox()
    rc, out = run(d)
    check("the corrected roadmaps pass", rc == 0, out.strip()[:200])
    shutil.rmtree(d, ignore_errors=True)

    # M1: the filed defect — v1.6 overstates v1.5
    d = sandbox()
    edit(d, V16, lambda s: s.replace(
        "v1.5 closed every one of its 34 issues",
        "v1.5 closed 35/35 of its issues", 1))
    rc, out = run(d)
    check("M1 v1.6 claiming v1.5 35/35 fails", rc != 0, out.strip()[:200])
    check("M1 names the roadmap the claim is about",
          "v1.5.md holds 34 story rows" in out, out.strip()[:200])
    shutil.rmtree(d, ignore_errors=True)

    # M2: within-document, v1.5
    d = sandbox()
    edit(d, V15, lambda s: s.replace("34/34 closed", "36/36 closed", 1))
    rc, out = run(d)
    check("M2 v1.5 contradicting its own table fails", rc != 0, out.strip()[:200])
    shutil.rmtree(d, ignore_errors=True)

    # M3: within-document, v1.6
    d = sandbox()
    edit(d, V16, lambda s: s.replace("23/24 closed", "23/17 closed", 1))
    rc, out = run(d)
    check("M3 v1.6 contradicting its own table fails", rc != 0, out.strip()[:200])
    shutil.rmtree(d, ignore_errors=True)

    # M4: unrelated n/n text must not trip it
    d = sandbox()
    def noise(s):
        return s.replace("## 1. Orientation baseline",
                         "## 1. Orientation baseline\n\n"
                         "Build tag 8888/4444; cost ratio 35 stages / 60 jokers; see 12/34 below.", 1)
    edit(d, V16, noise)
    rc, out = run(d)
    check("M4 unrelated n/n text does NOT trip the check", rc == 0, out.strip()[:200])
    shutil.rmtree(d, ignore_errors=True)

    passed = sum(1 for _, ok in results if ok)
    print(f"\n=== {passed} checks: {passed} passed, {len(results) - passed} failed ===")
    return 0 if passed == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())