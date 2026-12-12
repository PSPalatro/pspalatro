#!/usr/bin/env python3
"""check-docs-portable.py — the public corpus carries no local coordinates (GH #2611).

WHY THIS EXISTS
#2611 decided that `docs/` publishes. The change records are the bulk of it, and
they were written where the work happened, so they name the machine it happened on:
a home directory, a scratch log, a dispatch worktree. The scrub (tools/scrub_docs.py)
removes those once; this check is the rule that keeps them out afterwards, because a
corpus that is clean by memory is clean only until the next record. One check in the
existing gate shape, not a new system.

WHAT IT REFUSES (a subset of what the scrub rewrites, named in the message)
  - a local absolute path: /Users/<account>/…, /home/…, /Volumes/…, /tmp/…,
    /private/tmp/…, /var/folders/… — including one glued to the option that takes it
    (`-I/Users/…`, `-L/Users/…`, `--prefix=/Users/…`), where the flag is kept and the
    path is what the lint names.
  - a session or dispatch id: hermes-c20cf28d, worktree-silver-cloud-0f8f,
    agent-d2-pool, agent-c3-test, ses_…
  - an agent handle where the published corpus wants a role word: @hermes-agent,
    @opencode, @Scott

WHY IT DOES NOT REFUSE THESE (the false positives that would make it unusable)
  - `/dev/null`, `/usr/bin/env`, `/bin/bash`, `/opt/homebrew/bin/ppsspp`, `/etc/…` —
    a reader on another machine has them at the same path; they are not coordinates.
  - `~/.config/ppsspp/...` — home-relative: `~` means the *reader's* home.
  - `/nonexistent` and `/nonexistent/runtime` — fixture paths a record uses because
    they cannot exist.
  - a relative path (`docs/README.md`, `src/ui/menu.c`, `src/Users/manual.md`), prose
    (`and/or`), a URL (`https://example.com/Users/x`), a date (`2026-11-29`), an
    issue or PR number (`#2611`), a commit sha, a version string.
  - everything outside `docs/`.

WHY IT IS THE SCRUBBER'S OWN DETECTOR
  It calls `tools/scrub_docs.py` rather than restating the patterns. A lint that
  disagrees with the scrub is the worst of both: the scrub's `--check` passes and the
  lint fails, or the reverse, and the difference is invisible until someone is
  blocked. Here a token the scrubber rewrites is exactly a token the lint refuses.

USAGE
  python3 scripts/check-docs-portable.py            judge this checkout
  python3 scripts/check-docs-portable.py --root DIR judge another tree (selftest)
  python3 scripts/check-docs-portable.py --list     print the allow-lists and rules

Exit: 0 clean, 1 findings, 2 could not measure (not a git checkout).
"""

from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import scrub_docs  # noqa: E402  (the rule table lives with the scrub, deliberately)


def rel(path: Path, root: Path) -> str:
    try:
        return str(path.relative_to(root))
    except ValueError:
        return str(path)


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(description="docs/ carries no local coordinates (GH #2611)")
    ap.add_argument("--root", default=None, help="repository root (default: this tree)")
    ap.add_argument("--list", action="store_true", help="print the allow-lists and rules")
    args = ap.parse_args(argv)

    if args.list:
        return scrub_docs.main(["--list"])

    root = Path(args.root).resolve() if args.root else Path(
        subprocess.run(
            ["git", "rev-parse", "--show-toplevel"], check=False,
            capture_output=True, text=True).stdout.strip() or ".")

    files = scrub_docs.tracked_docs_files(root)
    if not files:
        print(f"check-docs-portable: no tracked files under docs/ in {root} — "
              f"nothing judged", file=sys.stderr)
        return 2

    findings = []
    for path in files:
        result = scrub_docs.scan_file(path, root)
        if result is None:
            continue
        findings.extend(result[0])

    if not findings:
        print(f"check-docs-portable: ok ({len(files)} file(s) under docs/, "
              f"no local path, session id or agent handle)")
        return 0

    for f in sorted(findings, key=lambda f: (str(f.path), f.line)):
        print(f"{rel(f.path, root)}:{f.line}: {f.category}: {f.token}"
              f"  ->  {f.replacement}")

    by_category: dict[str, int] = {}
    for f in findings:
        by_category[f.category] = by_category.get(f.category, 0) + 1
    cats = ", ".join(f"{k} {v}" for k, v in sorted(by_category.items()))
    print(f"check-docs-portable: FAILED — {len(findings)} token(s) in "
          f"{len({f.path for f in findings})} file(s) [{cats}]")
    print("  docs/ publishes (GH #2611): a local path becomes repo-relative or <local>,")
    print("  a session id is removed, an agent handle becomes a role word (build/plan).")
    print("  Fix with: make scrub-docs   (then re-run this check)")
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
