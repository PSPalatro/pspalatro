#!/usr/bin/env python3
"""doc-status.py — the figures on docs/STATUS.md are generated, not typed (GH #1561).

WHY THIS EXISTS
docs/STATUS.md is the single page for where the port stands, and it is prose —
which is what makes it readable and also what let it drift. It was written on
2026-09-18 against github/main 4c546a60 (v2691) and stated 15 open issues, 824
closed and 681 merged PRs. One day later the same numbers read 16 / 825 / 683 at
8a33d199 (v2699): every one of them hand-typed, every one of them silently wrong,
and nothing in the repository failed. The judgements on that page ("content
complete, release incomplete") do not rot; the numbers do. So the numbers move
into a generated block that `make status` rewrites, and the prose stays.

The page keeps its own stamp honest rather than its figures fresh: `--check`
verifies that the recorded sha exists in this repository and that the recorded
build number is the commit count of that sha, so a copied or imagined value fails
without needing the network. `--check` also bounds freshness: a stamp more than
FRESHNESS_COMMITS behind the mainline tip fails (#2254 — #2103 and #2237 were
both hand regenerations a week apart, because consistency alone passes a stale
stamp). Regenerating is one command.

USAGE
  make status                      # rewrite the generated blocks in docs/STATUS.md
  python3 scripts/doc-status.py            # print the blocks
  python3 scripts/doc-status.py --check    # gate form: 0 ok, 1 stale/invalid, 2 error
python3 scripts/doc-status.py --check-online   # also compare blocks to GitHub (needs gh)

`--check` runs offline from git alone, which is what the commit lane and
pre-merge gate can afford. `--check-online` adds the network check for a stale
generated queue (run it after closing issues, e.g. `make status-check`).

`PSP_LATRO_REF` selects an explicit integration ref (same override as
`check-suite-erosion.sh`); use it when checking a public-sync branch from a
private-clone worktree, where bare `origin/main` would be the private line.
"""

from __future__ import annotations

import os
import re
import subprocess
import sys

BEGIN = "<!-- BEGIN generated: make status -->"
END = "<!-- END generated: make status -->"
BEGIN_ISSUES = "<!-- BEGIN generated: make status issues -->"
END_ISSUES = "<!-- END generated: make status issues -->"
TARGET = "docs/STATUS.md"
MAINLINE_LIB = os.path.join(os.path.dirname(os.path.abspath(__file__)), "lib", "mainline.sh")

# #2254: the stamp may lag the mainline by this many commits before --check
# calls it stale. Derived from the observed rate: two hand regenerations a week
# (#2103, #2237) at ~37 commits/day (2026-10-12) puts the pain at ~260 commits;
# 120 (~3 days) fires an order of magnitude inside it, not on every merge.
FRESHNESS_COMMITS = 120

STAMP = re.compile(
    r"^\*\*Verified:\*\* (?P<date>\d{4}-\d{2}-\d{2}), `(?P<ref>[^`]+)` at "
    r"`(?P<sha>[0-9a-f]{7,40})` \(build `(?P<build>v\d+)`\)\."
)

TAG = re.compile(r"^\[(?P<tag>[a-z0-9-]+)\]")
TAG_ORDER = ("anim", "ui", "docs", "dev", "ci", "test")

def root() -> str:
    return os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def git(*args: str) -> str:
    out = subprocess.run(("git",) + args, cwd=root(), capture_output=True, text=True)
    if out.returncode != 0:
        raise SystemExit(f"git {' '.join(args)} failed: {out.stderr.strip()}")
    return out.stdout.strip()


def mainline_ref() -> str:
    """The integration line, asked of the one owner (#2462).

    This used to fall back to `refs/heads/main`, then HEAD. In the board's default
    checkout that local `main` is a kanban-merge line nobody builds from, so the page
    was stamped — and its freshness measured — against the wrong line (#1559). The
    shared resolver knows the answer or refuses; it is never guessed here.
    """
    explicit = os.environ.get("PSP_LATRO_REF", "").strip()
    cmd = ["bash", MAINLINE_LIB, "resolve", explicit] if explicit else ["bash", MAINLINE_LIB, "integration"]
    proc = subprocess.run(cmd, cwd=root(), capture_output=True, text=True)
    fields = (proc.stdout.rstrip("\n").split("\t") + [""] * 5)[:5]
    state, _name, full, _source, reason = fields
    if state == "OK" and full:
        return full
    raise SystemExit(reason or "no integration ref resolves in this checkout")


def count_paths(sha: str, names: list[str]) -> int:
    import io
    import tarfile
    import tempfile

    if not names:
        return 0
    with tempfile.TemporaryDirectory() as tmp:
        tar = subprocess.run(["git", "archive", sha, "--", *names], cwd=root(),
                             capture_output=True)
        if tar.returncode != 0:
            raise SystemExit(f"git archive {sha} failed: "
                             f"{tar.stderr.decode(errors='replace').strip()}")
        with tarfile.open(fileobj=io.BytesIO(tar.stdout)) as tf:
            tf.extractall(tmp, filter="data")
        total = 0
        for dp, _, fns in os.walk(tmp):
            for f in fns:
                with open(os.path.join(dp, f), encoding="utf-8", errors="replace") as fh:
                    total += sum(1 for _ in fh)
    return total


def count_lines_tree(sha: str, exts: tuple[str, ...]) -> int:
    """Lines across every file with those extensions anywhere in the tree at `sha`."""
    names = [n for n in git("ls-tree", "-r", "--name-only", sha).splitlines()
             if n.endswith(exts)]
    return count_paths(sha, names)


def count_lines(sha: str, top: str, exts: tuple[str, ...]) -> int:
    """Lines in the files of `top` with those extensions, as of `sha`.

    Counted from the tree at `sha`, never the working tree: the page is stamped
    with a sha, and figures measured from a dirty checkout would describe
    something else. One `git archive` beats a `git show` per file.
    """
    names = [n for n in git("ls-tree", "-r", "--name-only", sha, "--", top).splitlines()
             if n.endswith(exts)]
    return count_paths(sha, names)


def run_gh(args: list[str], extra: str = "") -> str:
    try:
        out = subprocess.run(["gh", *args], cwd=root(), capture_output=True, text=True)
    except FileNotFoundError:
        raise SystemExit("gh is not on PATH; the queue counts need `gh` and a network")
    if out.returncode != 0:
        msg = f"gh {' '.join(args)} failed: {out.stderr.strip()}"
        if extra:
            msg += "\n" + extra
        raise SystemExit(msg)
    return out.stdout


def gh_json(args: list[str]) -> int:
    raw = run_gh(args, "The queue counts need `gh` and a network; --check does not.")
    try:
        return int(raw.strip() or 0)
    except ValueError:
        raise SystemExit(f"gh {' '.join(args)} returned unexpected output: {raw.strip()[:120]!r}")


def gh_list(args: list[str]) -> list[dict]:
    import json
    raw = run_gh(args)
    try:
        data = json.loads(raw or "[]")
    except json.JSONDecodeError as exc:
        raise SystemExit(f"gh {' '.join(args)} returned invalid JSON: {exc}")
    if not isinstance(data, list):
        raise SystemExit(f"gh {' '.join(args)} returned {type(data).__name__}, expected a list")
    return data


def display_ref(ref: str) -> str:
    return ref.replace("refs/remotes/", "").replace("refs/heads/", "")


def identity_block(sha: str | None = None, ref_label: str | None = None) -> str:
    """The identity/queue block, for the mainline tip or an explicit stamped sha.

    `--check-online` passes the stamped sha and label so a page within the
    freshness bound (or generated in a differently named public clone) is
    judged against its own stamp, not against a newer mainline tip.
    """
    if sha is None:
        ref = mainline_ref()
        sha = git("rev-parse", ref)
        label = display_ref(ref)
    else:
        label = ref_label or sha[:7]
    short = git("rev-parse", "--short", sha)
    date = git("log", "-1", "--format=%ad", "--date=short", sha)
    build = git("rev-list", "--count", sha)
    merges = git("rev-list", "--merges", "--count", sha)
    first = git("log", "--reverse", "--format=%ad", "--date=short", sha).splitlines()[0]
    src = count_lines(sha, "src", (".c", ".h"))
    tests = count_lines(sha, "tests", (".c", ".h"))
    shell = count_lines_tree(sha, (".sh",))
    docs = count_lines(sha, "docs", (".md",))
    rows = [
        f"| Build | `v{build}` — `git rev-list --count`, not a semver release |",
        f"| History | {build} commits, {merges} merges, since {first} |",
        "| Queue | {open} open issues, {closed} closed, {prs} merged PRs |",
        f"| Code | {src // 1000}k lines of C in `src/`, {tests // 1000}k in `tests/`, "
        f"{shell // 1000}k shell, {docs // 1000}k docs |",
    ]
    open_n = gh_json(["issue", "list", "--state", "open", "--limit", "2000",
                      "--json", "number", "--jq", "length"])
    closed = gh_json(["issue", "list", "--state", "closed", "--limit", "2000",
                      "--json", "number", "--jq", "length"])
    prs = gh_json(["pr", "list", "--state", "merged", "--limit", "2000",
                   "--json", "number", "--jq", "length"])
    rows[2] = rows[2].format(open=open_n, closed=closed, prs=prs)
    return "\n".join([
        BEGIN,
        f"**Verified:** {date}, `{label}` "
        f"at `{short}` (build `v{build}`). Generated — `make status` rewrites this block; "
        "the commands are in the appendix.",
        "",
        "| | |",
        "|---|---|",
        *rows,
        END,
    ])


def issues_block() -> str:
    """The open queue, grouped by the tracker's own `[tag]` on each title.

    Deliberately not grouped by a judgement of this script's: the maintainer's
    areas (feel, hygiene, evidence, hardware) are an argument, and an argument
    belongs in prose. The bracket is on the issue title already.
    """
    issues = gh_list(["issue", "list", "--state", "open", "--limit", "200",
                      "--json", "number,title"])
    groups: dict[str, list[int]] = {}
    for i in issues:
        m = TAG.match(i["title"])
        groups.setdefault(m.group("tag") if m else "untagged", []).append(i["number"])
    order = [t for t in TAG_ORDER if t in groups]
    order += sorted(t for t in groups if t not in TAG_ORDER)
    lines = [BEGIN_ISSUES, ""]
    for tag in order:
        nums = sorted(groups[tag])
        label = tag if tag == "untagged" else f"[{tag}]"
        lines.append(f"- **{label}** — " + ", ".join(f"#{n}" for n in nums))
    lines += ["", f"{len(issues)} open issues, grouped by the tag on each title; "
                  "`gh issue list --state open` has the titles.", END_ISSUES]
    return "\n".join(lines)


def split_block(text: str, begin: str, end: str) -> tuple[str, str, str] | None:
    if begin not in text or end not in text:
        return None
    head, _, tail = text.partition(begin)
    body, _, after = tail.partition(end)
    return head, begin + body + end, after


def replace_block(text: str, begin: str, end: str, block: str, path: str) -> str:
    parts = split_block(text, begin, end)
    if parts is None:
        raise SystemExit(f"{path}: generated block markers {begin!r} / {end!r} not found")
    head, _, after = parts
    return f"{head}{block}{after}"


def block_text(text: str, begin: str, end: str) -> str:
    parts = split_block(text, begin, end)
    return parts[1] if parts else ""


def main() -> int:
    args = sys.argv[1:]
    unknown = [a for a in args if a not in ("--check", "--check-online")]
    if unknown:
        print(f"usage: {os.path.basename(sys.argv[0])} [--check] [--check-online]", file=sys.stderr)
        return 2

    path = os.path.join(root(), TARGET)
    try:
        text = open(path, encoding="utf-8").read()
    except OSError as exc:
        print(f"FATAL: cannot read {TARGET}: {exc}", file=sys.stderr)
        return 2

    if "--check" in args or "--check-online" in args:
        problems = []
        for begin, end in ((BEGIN, END), (BEGIN_ISSUES, END_ISSUES)):
            if begin not in text or end not in text:
                problems.append(f"{TARGET} is missing the generated block {begin}")
        stamp = next((STAMP.match(l) for l in text.split("\n") if STAMP.match(l)), None)
        stamp_sha = None
        stamp_ref = None
        stamp_known = False
        if not stamp:
            problems.append(f"{TARGET} carries no '**Verified:** <date>, `<ref>` at `<sha>` "
                            f"(build `<vN>`)' stamp")
        else:
            sha, build = stamp.group("sha"), int(stamp.group("build")[1:])
            stamp_sha, stamp_ref = sha, stamp.group("ref")
            known = subprocess.run(("git", "cat-file", "-e", f"{sha}^{{commit}}"),
                                   cwd=root(), capture_output=True).returncode == 0
            stamp_known = known
            if not known:
                problems.append(f"{TARGET} stamps sha {sha}, which is not a commit in this "
                                f"repository")
            else:
                if git("rev-list", "--count", sha) != str(build):
                    problems.append(f"{TARGET} stamps build v{build}, but {sha} is "
                                    f"v{git('rev-list', '--count', sha)}")
                try:
                    tip = mainline_ref()
                    behind = int(git("rev-list", "--count", f"{sha}..{tip}"))
                except (SystemExit, ValueError):
                    problems.append(f"{TARGET} stamps {sha}, whose distance to the "
                                    f"mainline could not be measured — freshness unknown")
                    behind = None
                else:
                    if behind > FRESHNESS_COMMITS:
                        problems.append(f"{TARGET}'s stamp is {behind} commits behind "
                                        f"{tip} (bound {FRESHNESS_COMMITS}, derived from "
                                        f"the observed ~2 regenerations/week) — regenerate "
                                        f"with 'python3 scripts/doc-status.py' (or: make status)")
        if "--check-online" in args:
            try:
                if stamp_sha is not None and stamp_known:
                    expected_identity = identity_block(sha=stamp_sha, ref_label=stamp_ref)
                else:
                    expected_identity = identity_block()
                expected_issues = issues_block()
            except SystemExit as exc:
                print(f"[COULD NOT AUDIT] status page online check: {exc}", file=sys.stderr)
                return 2
            if BEGIN in text and block_text(text, BEGIN, END) != expected_identity:
                problems.append(f"{TARGET}'s generated identity/queue block differs from the "
                                f"GitHub-grounded regeneration for its stamp — run `make status`")
            if BEGIN_ISSUES in text and block_text(text, BEGIN_ISSUES, END_ISSUES) != expected_issues:
                problems.append(f"{TARGET}'s generated issue queue differs from the current "
                                f"GitHub open issues — run `make status`")
        if problems:
            print("[FAIL] status page:")
            for p in problems:
                print(f"  · {p}")
            return 1
        assert stamp is not None  # problems above covers the absent case
        suffix = " (online blocks match GitHub)" if "--check-online" in args else ""
        print(f"status page ok: stamped at build v{int(stamp.group('build')[1:])}, "
              f"{behind} commit(s) behind the mainline (bound {FRESHNESS_COMMITS}), "
              f"block present, no hand-typed figures{suffix}")
        return 0

    new = replace_block(text, BEGIN, END, identity_block(), TARGET)
    new = replace_block(new, BEGIN_ISSUES, END_ISSUES, issues_block(), TARGET)
    open(path, "w", encoding="utf-8").write(new)
    print(f"rewrote {count_blocks(new)} generated block(s) in {TARGET}")
    return 0


def count_blocks(text: str) -> int:
    return sum(1 for b in (BEGIN, BEGIN_ISSUES) if b in text)


if __name__ == "__main__":
    sys.exit(main())
