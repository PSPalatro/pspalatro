#!/usr/bin/env python3
"""check-public-tracker.py — the public tracker document names nothing private (#2614).

WHY THIS EXISTS
    #2614 drafts the issue-tracker document the public repository would carry, and
    #2606 says triage stays private while development goes public. The document is
    the one artefact that crosses that line: it is written here, by someone with
    access to the private tracker, and it is read there, by someone who has none.

    That asymmetry is how a document starts describing things a stranger cannot do.
    The private tracker's own configuration is the natural thing to copy
    (`docs/agents/issue-tracker.md`), and it is wrong for a stranger in every command it
    gives: a claim ref that needs push access, a label that needs triage permission,
    a `-R` slug that addresses the private repo — or silently resolves to it — and a
    `github/main` remote a fork does not have. The private `CONTRIBUTING.md` already
    instructs a stranger to run a claim command that cannot arbitrate anything; the
    public document must not repeat that in a second place.

    Prose review does not catch this class reliably, because every individual line
    looks correct to the person who has the permission it assumes. So the public
    document is judged mechanically, by what it names and by what its commands do
    when the reader has only the public repo.

WHAT IT REFUSES
    1. the private-only operations, by concept as well as by exact name: the lease
       (`issue-lease`, and the bare word), the dispatch tooling, claim refs
       (`claims/<anything>`, `refs/heads/claims`), `gh-safe-close`, and the
       pre-flight gate. A document that explains how to claim must not name the
       mechanism it replaced.
    2. a session or dispatch identifier, an agent handle (with or without `@`), or a
       local absolute path — the first three read with the scrubber's own detector
       (`tools/scrub_docs.py`), so this rule and the #2611 scrub cannot disagree
       about what a coordinate is.
    3. a repository flag that names another repository — in every form `gh` accepts:
       `-R owner/repo`, `-R=owner/repo`, `--repo owner/repo`, `--repo=owner/repo`,
       quoted or not — and every `repos/<owner>/<repo>` API path.
    4. a `gh issue` / `gh pr` invocation that names no repository at all. This is the
       fork-404 case the document exists for: in a stranger's clone, a bare
       `gh issue view N` resolves to their fork and finds nothing. Naming the public
       repo is required, not merely preferable.
    5. the private repository's name at all, in prose as well as in a command, with
       any of its separators (`PSP-latro`, `PSP_latro`, `PSP latro`).
    6. `github/main` or the bare lowercase `github` remote, which a fork does not have.
    7. a document that does not name the public slug at all — a document neutered
       until it fails nothing is not a document that passes.

WHY IT REFUSES THE REMOVAL NOTE TOO
    "Removed on purpose: the lease, the claim refs" is not an exemption. A reader
    with no access cannot tell a prohibition from an instruction, and the copy that
    matters is the one that leaves this repository. The note belongs in the
    migration checklist, which is maintainer-facing and is not judged here.

WHY IT DOES NOT REFUSE `in-progress`
    The label survives the move: the maintainer still sets it after seeing a claim
    comment, and the public document says so. What does not survive is the label as
    a cross-session claim signal, and that is what rule 1 refuses.

WHY THE SELFTEST NAMES THE RULE
    `--selftest` asserts which rule fires, not that something fired. A suite that
    asserts `bool(findings)` cannot tell a live rule from a masked one: the first
    review of this check disabled both wrong-repo rules with `if False:` and the
    suite still reported 17/17, because the wrong-repo fixtures carried the private
    slug and the private-slug rule refused them instead. Each fixture therefore
    names its rule, the wrong-repo fixtures use an unrelated organisation so nothing
    can mask them, and every rule in the table must be expected by at least one
    fixture — so a rule that stops firing fails the suite.

USAGE
    python3 scripts/check-public-tracker.py              judge docs/public/issue-tracker.md
    python3 scripts/check-public-tracker.py --selftest   drive every rule against fixtures
    python3 scripts/check-public-tracker.py --target F   judge F (a review, or the selftest)

Exit: 0 clean, 1 findings, 2 could not measure (the target does not exist).
"""

from __future__ import annotations

import argparse
import re
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parent
PUBLIC_SLUG = "scotthawes/PSPalatro"
TARGET = "docs/public/issue-tracker.md"


@dataclass(frozen=True)
class Finding:
    line: int
    rule: str
    detail: str

    def __str__(self) -> str:
        return f"{self.line}: {self.rule}: {self.detail}"


# Each rule: (name, pattern, why). The message is read by the person fixing the
# document, so it says what to write instead wherever a replacement exists.
FORBIDDEN = [
    ("lease", re.compile(r"\bissue[-_ ]lease\b|\bleases?\b|\bleasing\b", re.IGNORECASE),
     "the lease does not exist in the public repo — the claim is a comment"),
    ("dispatch", re.compile(r"\bdispatch(?:es|ed|ing)?\b", re.IGNORECASE),
     "private dispatch tooling — say what the maintainer does, not what runs it"),
    ("claim-ref", re.compile(r"claims/[A-Za-z0-9._/-]*|refs/heads/claims", re.IGNORECASE),
     "claim refs are private branches; the public claim is a comment"),
    ("safe-close", re.compile(r"gh[-_]safe[-_]close", re.IGNORECASE),
     "maintainer-local tooling, not in the public repo"),
    ("pre-flight", re.compile(r"\bpre[-_ ]?flight\b", re.IGNORECASE),
     "the private pre-flight gate; it reads a label a stranger cannot set"),
    ("session-id", re.compile(r"\bsession[_ -]id\b|\bsession-[A-Za-z0-9]{4,}\b",
                              re.IGNORECASE),
     "a session identity has no place in a public document"),
    # Case-sensitive on purpose: "GitHub" is the product and `github.com` is its host;
    # lowercase `github` is this repository's second remote, which a fork does not have.
    ("github-remote", re.compile(r"(?<![A-Za-z0-9_.-])github(?![A-Za-z0-9_./-])"
                                 r"|\bgithub/main\b"),
     "a fork has one remote named origin; `github` is a private-clone convention"),
]

PRIVATE_SLUG = re.compile(r"\bpsp[-_ ]latro\b", re.IGNORECASE)
AGENT_HANDLE = re.compile(r"\bScott\b", re.IGNORECASE)
GH_INVOCATION = re.compile(r"\bgh\s+(?:issue|pr)\b")
REPO_FLAG = re.compile(
    r"(?:^|[\s(\"'`])(?:-R|--repo)(?:=|\s+)\s*"
    r"(?:\"([^\"]+)\"|'([^']+)'|([A-Za-z0-9_./-]+))")
API_PATH = re.compile(r"repos/([A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)")

FENCE = re.compile(r"^\s*```")
CODE_SPAN = re.compile(r"`[^`]*`")


def load_scrubber():
    """The #2611 detector, imported rather than restated (see check-docs-portable.py)."""
    sys.path.insert(0, str(REPO / "tools"))
    import scrub_docs  # noqa: PLC0415  (deliberate: the rule table lives with the scrub)

    return scrub_docs


def segments(text: str):
    """(line, text) for each command body the document offers.

    A fenced block is read line by line, with `\\` continuations joined so a
    wrapped command is judged whole. Outside a fence every backtick span is a
    segment of its own — so two commands on one line are judged separately — and
    the prose between spans is a segment too, so a bare command written as prose
    is judged like one in a block.
    """
    lines = text.splitlines()
    out: list[tuple[int, str]] = []
    in_fence = False
    pending = ""
    start = 0
    for i, raw in enumerate(lines, 1):
        if FENCE.match(raw):
            in_fence = not in_fence
            continue
        if in_fence:
            if not pending:
                start = i
                pending = raw.strip()
            else:
                pending += " " + raw.strip()
            if pending.endswith("\\"):
                pending = pending[:-1].rstrip()
                continue
            out.append((start, pending))
            pending = ""
            continue
        pos = 0
        for m in CODE_SPAN.finditer(raw):
            if raw[pos:m.start()].strip():
                out.append((i, raw[pos:m.start()]))
            out.append((i, m.group(0)))
            pos = m.end()
        if raw[pos:].strip():
            out.append((i, raw[pos:]))
    if pending:
        out.append((start, pending))
    return out


def command_findings(lineno: int, segment: str) -> list[Finding]:
    """What a copy of this text does when the reader has only the public repo."""
    out: list[Finding] = []
    flags: list[str] = []
    for m in REPO_FLAG.finditer(segment):
        slug = m.group(1) or m.group(2) or m.group(3)
        flags.append(slug)
        if slug != PUBLIC_SLUG:
            out.append(Finding(
                lineno, "wrong-repo",
                f"`-R {slug}` addresses another repository; every command here is "
                f"`-R {PUBLIC_SLUG}`"))
    for m in API_PATH.finditer(segment):
        if m.group(1) != PUBLIC_SLUG:
            out.append(Finding(
                lineno, "wrong-repo",
                f"`repos/{m.group(1)}` addresses another repository; every endpoint "
                f"here is `repos/{PUBLIC_SLUG}`"))
    if GH_INVOCATION.search(segment) and not flags:
        out.append(Finding(
            lineno, "bare-gh",
            "a `gh issue`/`gh pr` command must name the repository with "
            f"`-R {PUBLIC_SLUG}`; bare, it resolves to the reader's fork and 404s"))
    return out


def judge(path: Path, root: Path) -> list[Finding]:
    """Every finding, sorted by line then rule. Empty means clean."""
    text = path.read_text(encoding="utf-8")
    findings: list[Finding] = []

    for lineno, line in enumerate(text.splitlines(), 1):
        for name, pattern, why in FORBIDDEN:
            if pattern.search(line):
                findings.append(Finding(lineno, name, why))
        if PRIVATE_SLUG.search(line):
            findings.append(Finding(
                lineno, "private-slug",
                f"this document is for {PUBLIC_SLUG}, not the private repository"))
        if AGENT_HANDLE.search(line):
            findings.append(Finding(
                lineno, "agent-handle",
                "a person's handle has no place in a public document"))

    for lineno, segment in segments(text):
        findings.extend(command_findings(lineno, segment))

    if PUBLIC_SLUG not in text:
        findings.append(Finding(
            1, "no-public-slug",
            f"the document never names {PUBLIC_SLUG} — a tracker document for a "
            f"repository it does not name is the private one with the name removed"))

    scrub_docs = load_scrubber()
    result = scrub_docs.scan_file(path, root)
    if result is not None:
        for f in result[0]:
            findings.append(Finding(
                f.line, f.category,
                f"`{f.token}` is a local coordinate; the public document carries none"))

    return sorted(findings, key=lambda f: (f.line, f.rule))


def selftest() -> int:
    """Every rule driven to failure BY NAME, and a clean fixture driven to pass."""
    # The private slug is built from parts: this script ships with the tree, so it
    # must not itself name the private repository it teaches the check to refuse.
    priv = "PSP" + "-" + "latro"
    clean = (
        "---\ntype: reference\nstatus: done\n---\n\n"
        "# Issue tracker\n\n"
        f"**Reference** — the tracker for `{PUBLIC_SLUG}`.\n\n"
        f"- View issue: `gh issue view N -R {PUBLIC_SLUG} --json number,title`\n"
        f"- Sub-issues: `gh api repos/{PUBLIC_SLUG}/issues/N/sub_issues`\n"
        "- Claim: comment on the issue; the maintainer adds `in-progress`.\n"
    )

    # (label, text, the rule that MUST fire; None means the fixture is clean)
    cases = [
        ("clean fixture", clean, None),

        ("lease by name", clean + "\n`bash scripts/issue-lease.sh claim 1 x`\n", "lease"),
        ("lease as a concept", clean + "\nThe lease is gone; claiming is a comment.\n",
         "lease"),
        ("dispatch", clean + "\n`scripts/dispatch.py --pick`\n", "dispatch"),
        ("claim ref by name", clean + "\n`refs/heads/claims/issue-7`\n", "claim-ref"),
        ("claim ref bare", clean + "\nPush a `claims/12` branch.\n", "claim-ref"),
        ("gh-safe-close", clean + "\nRun `gh-safe-close.sh 7`.\n", "safe-close"),
        ("pre-flight by name", clean + "\n`pre-flight-claim-check.sh` still runs.\n",
         "pre-flight"),
        ("pre-flight as a concept", clean + "\nRun the pre-flight gate first.\n",
         "pre-flight"),
        ("session id name", clean + "\nThe session id is private.\n", "session-id"),
        ("session id shape", clean + "\nclaimed by `session-abc12345`.\n", "session-id"),

        ("private slug", clean + f"\nSee `scotthawes/{priv}`.\n", "private-slug"),
        ("private slug with a space", clean + f"\nCopied from PSP {priv[4:]}.\n",
         "private-slug"),

        ("wrong -R", clean + "\n`gh issue view 1 -R otherorg/repo`\n", "wrong-repo"),
        ("wrong -R=", clean + "\n`gh issue view 1 -R=otherorg/repo`\n", "wrong-repo"),
        ("wrong --repo", clean + "\n`gh issue view 1 --repo otherorg/repo`\n",
         "wrong-repo"),
        ("wrong --repo=", clean + "\n`gh issue view 1 --repo=otherorg/repo`\n",
         "wrong-repo"),
        ("wrong -R quoted", clean + "\n`gh issue view 1 -R \"otherorg/repo\"`\n",
         "wrong-repo"),
        ("wrong api path", clean + "\n`gh api repos/otherorg/repo/issues/1`\n",
         "wrong-repo"),

        ("bare gh command", clean + "\n`gh issue view 1`\n", "bare-gh"),
        ("bare gh command in prose", clean + "\nRun gh issue list --label bug.\n",
         "bare-gh"),

        ("github remote with a ref", clean + "\nIt is at `github/main`.\n", "github-remote"),
        ("github remote bare", clean + "\nPush to the `github` remote.\n", "github-remote"),

        ("no slug at all", "# Tracker\n\n**Reference** — nothing here.\n",
         "no-public-slug"),

        ("session token", clean + "\nclaimed by `ses_abcdef12345678`.\n", "session"),
        ("agent handle", clean + "\nReported by @Scott.\n", "handle"),
        ("agent handle without @", clean + "\nReported by Scott.\n", "agent-handle"),
        ("absolute path", clean + "\nLog: /Users/scott/log.txt\n", "path"),
    ]

    # Every rule must be expected by a fixture. If a rule is deleted, or its body
    # stops firing, the fixture that names it fails above AND leaves a hole here.
    required = ({name for name, _, _ in FORBIDDEN}
                | {"private-slug", "agent-handle", "wrong-repo", "bare-gh",
                   "no-public-slug", "session", "handle", "path"})

    checks = 0
    failures = 0
    expected_seen: set[str] = set()

    with tempfile.TemporaryDirectory(prefix="public-tracker.") as tmp:
        root = Path(tmp)
        target = root / "tracker.md"
        for label, text, want in cases:
            target.write_text(text, encoding="utf-8")
            checks += 1
            found = judge(target, root)
            rules = {f.rule for f in found}
            if want is None:
                ok = not found
            else:
                ok = want in rules
                if ok:
                    expected_seen.add(want)
            if ok:
                print(f"ok: {label} ({'passed' if want is None else want})")
                continue
            failures += 1
            print(f"FAILED: {label}: expected {want or 'no finding'}, "
                  f"got {sorted(rules) or 'no finding'}")
            for f in found:
                print(f"          {f}")

    missing = sorted(required - expected_seen)
    for name in missing:
        checks += 1
        failures += 1
        print(f"FAILED: no fixture expects rule `{name}` — the rule table and this "
              f"suite disagree")

    print(f"check-public-tracker selftest: {checks - failures}/{checks} verdicts as "
          f"expected, {len(expected_seen & required)}/{len(required)} rules covered")
    return 0 if failures == 0 else 1


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(
        description="the public tracker document names nothing private (GH #2614)")
    ap.add_argument("--selftest", action="store_true",
                    help="drive every rule against fixtures instead of the tree")
    ap.add_argument("--target", default=None,
                    help=f"file to judge (default: {TARGET})")
    ap.add_argument("--root", default=None,
                    help="repository root the scrub resolves paths against (default: this tree)")
    args = ap.parse_args(argv)

    if args.selftest:
        return selftest()

    root = Path(args.root).resolve() if args.root else REPO
    target = Path(args.target) if args.target else root / TARGET
    if not target.is_file():
        print(f"check-public-tracker: cannot measure — {target} does not exist",
              file=sys.stderr)
        print(f"  the public tracker document is {TARGET} (#2614). If it moved, either "
              f"move TARGET with it or retire this check and its make wiring — the "
              f"retirement step is in docs/public/tracker-migration.md §0.", file=sys.stderr)
        return 2

    findings = judge(target, root)
    try:
        shown = target.relative_to(root)
    except ValueError:
        shown = target
    if not findings:
        print(f"check-public-tracker: ok ({shown} names no private-only operation, "
              f"no session id, no private slug, and names the public repo on every "
              f"`gh issue` command)")
        return 0

    for f in findings:
        print(f"{shown}:{f}")
    print(f"check-public-tracker: FAILED — {len(findings)} finding(s) in {shown}")
    print("  #2614: the public document is read by someone with no access to this")
    print("  repository. Every command in it must work for them, and every name in it")
    print("  must exist in the public repo. `docs/public/tracker-migration.md` is the")
    print("  maintainer-facing place for the mechanisms this document leaves out.")
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
