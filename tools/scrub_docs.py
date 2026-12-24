#!/usr/bin/env python3
"""scrub_docs.py — strip the corpus's machine coordinates, keep its argument (GH #2611).

WHY THIS EXISTS
#2611 decided that every change record under `docs/` publishes, and that the records
publish *scrubbed*: a public reader should see the decision, the measurement and the
date, and should not see which laptop, worktree or dispatch session produced them.
The same decision says the scrub is a script rather than 556 per-record judgements,
because a rule applied to the corpus is reviewable and a hand-edited record is not.

WHAT IT REWRITES (the four categories #2611 names, nothing more)

  path     an absolute path that names a local machine — a home directory, a scratch
           directory, a mounted volume. It becomes repo-relative when it points at a
           path in this checkout (so a citation still resolves), and `<local>/…`
           otherwise. A path glued to the option that takes it (`-I/Users/…`,
           `-L/Users/…`, `--prefix=/Users/…`) is the same coordinate: the flag is
           kept and only the path is rewritten, so the command still runs once the
           reader substitutes a directory. System locations (`/dev/null`,
           `/usr/bin/env`, `/bin/bash`, `/opt/homebrew/bin/ppsspp`, `/etc/…`) are NOT
           coordinates: a reader on another machine has them at the same place, so
           they are left alone.
  session  a dispatch or session identifier (`hermes-c20cf28d`, `worktree-silver-
           cloud-0f8f`, `agent-d2-pool`, `agent-c3-test`, `ses_…`) becomes `<dispatch>`,
           `<session>` or `<agent>`.
  handle   an agent handle becomes a role word: `@hermes-agent` → `build agent`,
           `@opencode` → `plan agent`, `@Scott` → `owner`. The two role words are the
           ones AGENTS.md defines (build / plan); the project owner is `owner`.
  owner    the `Owner` cell of a change record carries a handle too (`work-horse`,
           `agent-e`, `orchestrator`). A value with no role in AGENTS.md becomes
           `<agent>`; the owner and the two roles map as above.

WHAT IT DELIBERATELY LEAVES ALONE, AND WHY

- Dates, issue/PR numbers, commit shas, decisions and measurements. #2611 keeps them.
- `~/.config/...` is home-relative, not absolute, and `~` means the *reader's* home, so
  it carries no coordinate. (Reported, not rewritten: see the change record.)
- Branch names under `docs/audit/` that embed a session (`agent-d2/issue-1838`). A
  branch name is a repository fact an audit table is *about*; renaming it would make the
  table claim a branch that never existed. #2611 does not cover this class, so it is
  reported rather than silently rewritten.
- `/nonexistent` and `/nonexistent/runtime`: fixture paths a record uses *because* they
  cannot exist. Rewriting them to `<local>/nonexistent` would keep the meaning, but the
  point of the token is that it is rooted and absent; it is allow-listed by name instead.
- A relative path (`src/Users/…`, `and/or`) and a URL (`https://host/Users/…`): the rule
  fires on an absolute path, and the boundary in front of the slash is what keeps the
  two apart. A path is only matched when the character before it (or before its option
  flag) is not a word character, `:`, `~` or `/` — so a slash *inside* a longer token is
  not a coordinate.

USAGE
  python3 tools/scrub_docs.py            rewrite tracked text files under docs/
  python3 tools/scrub_docs.py --check    report only, write nothing; exit 1 on findings
  python3 tools/scrub_docs.py --root DIR judge another tree (used by the selftest)
  python3 tools/scrub_docs.py --list     print the rule table and the allow-lists

Exit: 0 clean (or scrubbed), 1 findings under --check, 2 could not measure.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

# ── what counts as a text file in the corpus ────────────────────────────────
# .md and .row are the corpus; the rest are documents that can carry a path.
TEXT_SUFFIXES = {".md", ".row", ".html", ".svg", ".excalidraw", ".json", ".txt",
                 ".yml", ".yaml", ".css", ".js"}

# ── absolute paths ──────────────────────────────────────────────────────────
# A local root is a directory whose location names a machine or an account. The
# allow-list is the other half of the rule and is the part a reader needs to see,
# so it is data with a reason per entry.
LOCAL_ROOTS = ("Users", "home", "Volumes", "tmp")
LOCAL_ROOT_RE = r"(?:Users|home|Volumes|tmp|private/(?:tmp|var/folders)|var/folders)"

# System locations: identical on every machine of the platform, so not a coordinate.
SYSTEM_ROOTS = {
    "dev": "/dev/null and friends exist at this path everywhere",
    "usr": "toolchain install location",
    "bin": "POSIX tool location",
    "sbin": "POSIX tool location",
    "etc": "OS configuration location",
    "lib": "OS library location",
    "lib64": "OS library location",
    "opt": "/opt/homebrew is a standard tool location, not a personal one",
    "proc": "kernel pseudo-filesystem",
    "sys": "kernel pseudo-filesystem",
    "var": "OS state location; /var/... vs /private/var/... is a realpath fact",
    "private": "/private/var is an OS location (its /private/tmp half is local)",
}

# Fixture paths that must stay absolute and absent for the record to mean anything.
ALLOWED_LITERAL_PATHS = {
    "/nonexistent": "a fixture path chosen because it cannot exist (runtime-absent cases)",
    "/nonexistent/runtime": "the golden gate's absent-runtime fixture",
}

# A path can be glued to the option that takes it — GNU getopt syntax allows
# `-I/Users/…` and `-L/Users/…` with no space — so the boundary in front of the
# slash is sometimes a flag rather than whitespace. A fixed-width lookbehind cannot
# express "a dash and a variable option word", so the flag (when present) is part of
# the match and the rewrite puts it back: `-I/Users/…` becomes `-I<local>/…`, which
# keeps the recipe runnable once the reader substitutes a directory.
#
# The boundary stays narrow on purpose. The leading dash must be followed by a
# letter, so prose like `and/or` (no dash, and no local root) and `well-tested`
# (never a slash) are untouched; the character before the dash must still be a
# non-word character, so a relative path (`src/Users/manual.md`) and a URL
# (`https://example.com/Users/x`) do not match; and `--prefix=/Users/…` needs no
# new rule — `=` is already a boundary, and was already caught.
ABS_PATH_RE = re.compile(
    r"(?<!<local>)(?<![\w.:/~-])(?P<flag>-[A-Za-z][A-Za-z0-9+_.-]*)?/"
    r"(?P<kind>" + LOCAL_ROOT_RE + r")(?P<rest>/[^\s`'\"()\[\]|,;]*)?")

TRAILING_PUNCT = ".,;:!?>"

# A checkout name is not part of a repo-relative path: strip it before asking
# whether the remainder is in the tree.
CHECKOUT_SEGMENT_RE = re.compile(r"(?i)^psp-latro(-[a-z0-9._-]+)?$")


def _strip_checkout(tail: str) -> str:
    segs = tail.strip("/").split("/")
    if len(segs) >= 2 and segs[0] == "projects" and CHECKOUT_SEGMENT_RE.match(segs[1]):
        return "/".join(segs[2:])
    if segs and CHECKOUT_SEGMENT_RE.match(segs[0]):
        return "/".join(segs[1:])
    return "/".join(segs)


def replacement_for_path(match: re.Match, root: Path) -> str:
    """The repo-relative path when it names one, `<local>/…` otherwise.

    The machine-specific part is the root (and, under a home directory, the account
    name). Everything after it is kept: `<local>/tmp` still says "scratch", and
    `<local>/tmp` vs `<local>/private/tmp` still shows the macOS realpath fact a
    record may be explaining. A checkout name is dropped only when the remainder
    resolves in this tree, so a citation becomes repo-relative — otherwise it stays
    visible as the local directory it was.
    """
    kind = match.group("kind")
    rest = (match.group("rest") or "").rstrip(TRAILING_PUNCT)
    segs = rest.strip("/").split("/") if rest.strip("/") else []
    if kind in ("Users", "home", "Volumes"):
        segs = segs[1:]                      # the account / volume name
    elif kind == "tmp":
        segs = ["tmp"] + segs
    elif kind == "private/tmp":
        segs = ["private", "tmp"] + segs
    tail = "/".join(segs)

    candidate = _strip_checkout(tail) if tail else ""
    if candidate and (root / candidate).exists():
        return candidate
    if tail and (root / tail).exists():
        return tail
    return "<local>" + ("/" + tail if tail else "")


# ── session and dispatch ids ────────────────────────────────────────────────
# Narrow on purpose: `agent-of-empires` is a product name, `agent-side` and
# `agent-workflow` are prose, so a bare `agent-…` prefix is not a session id.
# A branch name (`agent-d2/issue-1838`) is a repo fact, matched by neither.
SESSION_RULES = [
    ("dispatch", re.compile(r"\bhermes-[0-9a-f]{8}\b"), "<dispatch>"),
    ("session", re.compile(r"\bworktree-[a-z]+-[a-z]+-[0-9a-f]{4}\b"), "<session>"),
    ("agent", re.compile(r"\bagent-[a-z][0-9]+(?:-[a-z0-9]+)*\b"), "<agent>"),
    ("agent", re.compile(r"\bagent-[a-z]-pool\b"), "<agent>"),
    ("session", re.compile(r"\b(?:ses|sess|session)_[A-Za-z0-9]{8,}\b"), "<session>"),
    # agent `e3`, agent **a2** — a short session label in prose
    ("agent", re.compile(r"\bagent (?:\*\*|`)([a-z0-9]{1,3})(?:\*\*|`)(?![\w-])"),
     "agent <agent>"),
]

# ── agent handles ───────────────────────────────────────────────────────────
# Role words are the two AGENTS.md defines, plus `owner` for the project owner.
HANDLE_RULES = [
    ("build agent", re.compile(r"@hermes-agent\b")),
    ("build agent", re.compile(r"(?<![\w/@.-])hermes-agent\b")),
    ("plan agent", re.compile(r"@opencode\b")),
    ("owner", re.compile(r"@Scott\b")),
    ("art director", re.compile(r"@art-director\b")),
    ("<agent>", re.compile(r"@agent-[a-z0-9-]+\b")),
]

# ── Owner cells ─────────────────────────────────────────────────────────────
# A value already written as a role word (or `—`) is left alone; a handle becomes
# the role it performed when AGENTS.md defines one, `<agent>` otherwise.
OWNER_ROW_RE = re.compile(r"^(\s*\|\s*Owner\s*\|\s*)([^|]*?)(\s*\|.*)$")
OWNER_VALUES = {
    "work-horse": "<agent>",
    "orchestrator": "<agent>",
    "agent-e": "<agent>",
    "hindustanis": "<agent>",
    "graphics-programmer": "<agent>",
    "OpenCode (this session)": "plan agent",
    "scotthawes": "owner",
}


@dataclass
class Finding:
    path: Path
    line: int
    category: str
    token: str
    replacement: str


def _replace_all(pattern: re.Pattern, text: str, repl: str, category: str,
                 path: Path, lineno: int, out: list[Finding]) -> str:
    def sub(m: re.Match) -> str:
        out.append(Finding(path, lineno, category, m.group(0), repl))
        return repl
    return pattern.sub(sub, text)


def scrub_line(line: str, path: Path, lineno: int, root: Path,
               findings: list[Finding]) -> str:
    text = line

    # 1. the Owner cell (a handle in a fixed position, not prose)
    m = OWNER_ROW_RE.match(text)
    if m and m.group(2).strip() in OWNER_VALUES:
        old = m.group(2).strip()
        new = OWNER_VALUES[old]
        findings.append(Finding(path, lineno, "owner", old, new))
        text = f"{m.group(1)}{new}{m.group(3)}"

    # 2. absolute local paths
    def path_sub(m: re.Match) -> str:
        token = m.group(0)
        flag = m.group("flag") or ""
        # The allow-list names paths, not the option that carries them.
        path_only = token[len(flag):]
        bare = path_only.rstrip(TRAILING_PUNCT)
        if bare in ALLOWED_LITERAL_PATHS:
            return token
        suffix = path_only[len(bare):]
        new = flag + replacement_for_path(m, root)
        findings.append(Finding(path, lineno, "path", token, new + suffix))
        return new + suffix
    text = ABS_PATH_RE.sub(path_sub, text)

    # 3. session and dispatch ids
    for category, pattern, repl in SESSION_RULES:
        text = _replace_all(pattern, text, repl, category, path, lineno, findings)

    # 4. agent handles
    for repl, pattern in HANDLE_RULES:
        text = _replace_all(pattern, text, repl, "handle", path, lineno, findings)

    return text


def tracked_docs_files(root: Path) -> list[Path]:
    try:
        raw = subprocess.run(
            # --others as well as --cached: a record is written, then scrubbed, then
            # committed, so at scrub time the new record is not in the index yet. A
            # scrub that only saw tracked files would leave every new record unscanned.
            ["git", "-C", str(root), "ls-files", "-z", "--cached", "--others",
             "--exclude-standard", "--", "docs"],
            check=True, capture_output=True).stdout
    except (subprocess.CalledProcessError, FileNotFoundError):
        # An export has no .git: it is a plain directory, and every file in it is by
        # definition tracked. Returning [] here made the gate answer "nothing judged"
        # on the very tree that becomes public (#2652 found it), which is the
        # could-not-audit-reads-as-pass shape this check exists to prevent.
        docs = root / "docs"
        if not docs.is_dir():
            print(f"scrub_docs: no docs/ under {root} — nothing to scan", file=sys.stderr)
            return []
        return sorted(p for p in docs.rglob("*")
                      if p.is_file() and p.suffix.lower() in TEXT_SUFFIXES)
    files = []
    for rel in raw.split(b"\0"):
        if not rel:
            continue
        p = root / rel.decode("utf-8", "surrogateescape")
        if p.suffix.lower() in TEXT_SUFFIXES and p.is_file():
            files.append(p)
    return sorted(files)


def scan_file(path: Path, root: Path) -> tuple[list[Finding], str] | None:
    """Findings and the rewritten text, or None for a file that is not text."""
    try:
        data = path.read_bytes()
    except OSError as exc:
        print(f"scrub_docs: cannot read {path}: {exc}", file=sys.stderr)
        return None
    original = data.decode("utf-8", "surrogateescape")
    findings: list[Finding] = []
    lines = original.splitlines(keepends=True)
    rewritten = "".join(
        scrub_line(line, path, i, root, findings) for i, line in enumerate(lines, 1))
    return findings, rewritten


def rel(path: Path, root: Path) -> str:
    try:
        return str(path.relative_to(root))
    except ValueError:
        return str(path)


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(description="scrub local coordinates from docs/ (GH #2611)")
    ap.add_argument("--check", action="store_true",
                    help="report only; write nothing; exit 1 on findings")
    ap.add_argument("--root", default=None, help="repository root (default: this tree)")
    ap.add_argument("--list", action="store_true", help="print the rule table and exit")
    ap.add_argument("files", nargs="*", help="optional explicit files (default: tracked docs/)")
    args = ap.parse_args(argv)

    if args.list:
        print("absolute-path local roots:", ", ".join(LOCAL_ROOTS))
        print("\nsystem roots left alone (not coordinates):")
        for k, why in sorted(SYSTEM_ROOTS.items()):
            print(f"  /{k}/  — {why}")
        print("\nallow-listed literal paths:")
        for k, why in sorted(ALLOWED_LITERAL_PATHS.items()):
            print(f"  {k}  — {why}")
        print("\nsession/dispatch rules:")
        for cat, pat, repl in SESSION_RULES:
            print(f"  {cat:9} {pat.pattern}  ->  {repl}")
        print("\nhandle rules:")
        for repl, pat in HANDLE_RULES:
            print(f"  handle    {pat.pattern}  ->  {repl}")
        print("\nOwner-cell values:")
        for k, v in sorted(OWNER_VALUES.items()):
            print(f"  {k}  ->  {v}")
        return 0

    if args.root:
        root = Path(args.root).resolve()
    else:
        try:
            root = Path(subprocess.run(
                ["git", "rev-parse", "--show-toplevel"], check=True,
                capture_output=True, text=True).stdout.strip())
        except (subprocess.CalledProcessError, FileNotFoundError):
            print("scrub_docs: not in a git checkout; pass --root DIR", file=sys.stderr)
            return 2

    if args.files:
        files = [(root / f).resolve() for f in args.files]
    else:
        files = tracked_docs_files(root)
    if not files:
        print(f"scrub_docs: no tracked text files under docs/ in {root}", file=sys.stderr)
        return 2

    by_category: dict[str, int] = {}
    changed_files = 0
    all_findings: list[Finding] = []
    skipped: list[tuple[Path, str]] = []

    for path in files:
        result = scan_file(path, root)
        if result is None:
            skipped.append((path, "unreadable"))
            continue
        findings, rewritten = result
        if findings:
            changed_files += 1
            all_findings.extend(findings)
        if not args.check and findings:
            path.write_bytes(rewritten.encode("utf-8", "surrogateescape"))

    # exactly what changed: one line per file that changed, plus the category totals
    per_file: dict[Path, list[Finding]] = {}
    for f in all_findings:
        per_file.setdefault(f.path, []).append(f)

    mode = "check" if args.check else "scrub"
    for path, fs in sorted(per_file.items()):
        cats: dict[str, int] = {}
        for f in fs:
            cats[f.category] = cats.get(f.category, 0) + 1
        detail = ", ".join(f"{k} {v}" for k, v in sorted(cats.items()))
        print(f"{mode}: {rel(path, root)}: {len(fs)} token(s) ({detail})")
        if args.check:
            for f in fs:
                print(f"  {rel(f.path, root)}:{f.line}: {f.category}: {f.token}"
                      f"  ->  {f.replacement}")
        for k, v in cats.items():
            by_category[k] = by_category.get(k, 0) + v

    for path, why in skipped:
        print(f"{mode}: skipped {rel(path, root)}: {why}")

    total = sum(by_category.values())
    cats = ", ".join(f"{k} {v}" for k, v in sorted(by_category.items())) or "none"
    print(f"{mode}: {len(files)} file(s) scanned, {changed_files} changed, "
          f"{total} token(s) [{cats}], {len(skipped)} skipped")
    if args.check and total:
        print("scrub_docs: findings — run `make scrub-docs` to rewrite, then re-check",
              file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
