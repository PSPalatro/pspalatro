#!/usr/bin/env python3
"""export_public_tree.py — produce the tree that would be published, and say what is wrong with it.

WHY THIS EXISTS
#2613 asks what the first public commit contains. Everything upstream of that question is a
decision already taken (#2606's map): HEAD carries code, docs and our own SVGs only, and no
game-derived file may cross the line. What was missing is the thing that *makes* the tree
from a ref and then reports its shape, so the flip is a measurement rather than a rehearsal.
This is that thing. It decides nothing: it applies #2609's rules, holds #2617's group at the
door, and puts every judgement it cannot make in front of a reader, with a path and a line.

WHAT IT DOES

  1. `git archive <ref>` — never a checkout. The output carries the tree and nothing else:
     no `.git`, no objects, no reflog, so "no history" is a property of the method rather
     than a promise about it. (`git archive` also honours `export-ignore`; if the ref's
     `.gitattributes` carries any, they are reported, because a silent drop is exactly the
     kind of quiet this script exists to refuse.)
  2. Applies the exclusion decided on #2609 — the four image groups — and, since #2633, the
     save-state captures under `tests/integration/save_states/states/`, which a `.ppst` of
     40.5 MB inflated guest RAM makes derived rather than source. It removes every path the
     rules name. The rules are PARSED OUT OF THE GUARD (`scripts/check-no-game-assets.sh`, its
     `classify()` arm table), not restated here: a second copy of the list would drift from
     the one the merge gate runs, and the drift would under-refuse quietly. The guard's own
     canary paths are parsed with it and re-asserted, so a busted parse is an error, not a pass.
  3. Drops the 68 captured frames by default. #2617 (adopted 2026-12-03) decided the public
     tree keeps the harness and the map and drops the frames, so the safe shape is what
     happens when nobody passes a flag. `--keep-goldens` restores them for a private tree,
     whose local pixel gate needs the frames; the summary line says which shape was built.
     If the guard's deferred arm has been uncommented (the decision landed as a rule) the
     group is refused either way, and the script says so.
  4. Prints a manifest: file count, bytes by top-level directory, the largest 20 files, and
     one line per removed path with the rule that removed it.
  5. Refuses to be quiet about what it cannot classify. A path under `assets/`, `docs/images/`
     or `tests/integration/golden/` that no rule and no recorded provenance verdict covers is
     a FINDING — the export still writes the tree so the reader can see it, and exits 1.
  6. Scans the exported text for references to what it removed (`file:line`), splitting a
     broken embed/link from a bare mention, and splitting a live document from a change
     record or archive page, where naming a file that no longer exists is the point.

WHAT IT DELIBERATELY DOES NOT DECIDE

  - #2609 §6.2 (`assets/originals/guidb/*.json`): derived METADATA, no pixels, refused by no
    rule. It passes, listed, with the open decision attached.
  - #2609 §6.5 (`assets/runtime/fonts/*`): ours pending a licence review. Passes, flagged.
  - #2611's docs scrub, #2493's AGENTS slimming, the rename, and `mcp-ppsspp-install/`: other
    tickets. A path this script exports may still be rewritten or withdrawn by them.
  - Whether the result *should* publish. That is the lawyer's read and the flip's call.

WHAT IT CANNOT SEE — and must not pretend to
  - game art at a path no rule names, in a new directory, whose bytes match nothing. Path
    matching is not a human review; the finding list narrows the gap, it does not close it.
  - history. It exports one ref. Whether that ref's ancestors carry the art is #2607's
    measurement and #2613's question, not this script's.
  - a reference a `grep` cannot reach: a path built at runtime, a name behind a macro, an
    external link that used to resolve. The scan is a net, not a proof.

USAGE
    python3 tools/export_public_tree.py origin/main /tmp/public-tree
    python3 tools/export_public_tree.py origin/main /tmp/t --keep-goldens
    python3 tools/export_public_tree.py origin/main /tmp/t --rules-ref origin/prototype/2609-guard
    python3 tools/export_public_tree.py --list-rules          # show the sourced table
    python3 tools/export_public_tree.py --help

`--rules-ref` exists for one window only: while the guard lives on a prototype branch and has
not yet merged to `main`. Post-flip it is unnecessary, and passing it afterwards would judge
today's tree by a rule table nobody runs — so the manifest always names the ref it used.

EXIT (three outcomes, never a fourth — the contract in scripts/lib/verdict.sh)
    0  ok               tree written, every enumerated path classified, nothing refused is
                        still referenced from a live document
    1  findings         the tree is written, but something is unclassified or a live document
                        points at a removed path. Not publishable as it stands.
    2  could-not-audit  no tree was written: the rule table could not be sourced or failed its
                        canary, the ref is not a ref, the guard refuses nothing, or the output
                        would land somewhere it must not. FAILS CLOSED — an export that cannot
                        classify must not hand back a tree that looks clean.
"""

from __future__ import annotations

import argparse
import fnmatch
import json
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
from dataclasses import dataclass
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scripts" / "lib"))
import guard_rules  # noqa: E402  (the rule table is parsed once, for both consumers)
from guard_rules import GOLDEN_DIR, Rule, RuleTable, Unauditable, parse_rule_table  # noqa: E402,F401

GUARD_PATH = "scripts/check-no-game-assets.sh"

# The directories this script is willing to pass without a rule, because #2607 recorded a
# verdict for what lives there. A path here with no entry is a finding (see KNOWN).
WATCHED = ("assets/", "docs/images/", GOLDEN_DIR)

OURS = "OURS"
OPEN = "OPEN"  # passes, but a decision is attached to it

# path glob (lowercased) -> (status, note). Every note cites the measurement or ticket that
# produced it, so a reader can disagree with the entry instead of taking it on trust.
# #2607 is `research/provenance.md`; the guard header carries #2609's exclusions.
KNOWN: tuple[tuple[str, str, str], ...] = (
    ("assets/generated/*", OURS,
     "#2607 — our SVG pipeline and its renders (recipes/specs/ui/svg/svg-out); no rule names it"),
    ("assets/manifest.json", OURS, "#2607 — build input"),
    ("assets/settings.ini", OURS, "#2607 — build input"),
    ("assets/originals/editions.png", OURS,
     "#2607 — tools/generate_ui_assets.py; drift-pinned by `make check-ui-asset-drift`"),
    ("assets/originals/rounded_rect.png", OURS,
     "#2607 — tools/generate_ui_assets.py; drift-pinned"),
    ("assets/originals/rounded_rect_border.png", OURS,
     "#2607 — tools/generate_ui_assets.py; drift-pinned"),
    ("assets/originals/rounded_rect_white.png", OURS,
     "#2607 — orphan: produced by no tool and unused, the runtime draws it in "
     "src/graphics_procedural.c"),
    # #2909 — the baked felt and splash backdrops. Ours by regeneration, not by assertion:
    # both .png sources re-render pixel-identical with the committed tools and both .t8
    # companions (what ships) re-render BYTE-identical.
    ("assets/originals/felt_paint.png", OURS,
     "#2909 — tools/gen_felt_texture.py default palette (CHG-2688); pixel-identical on "
     "regeneration, .t8 byte-identical"),
    ("assets/originals/felt_paint.t8", OURS,
     "#2909 — palettised companion of felt_paint.png; reproduces byte-identically"),
    ("assets/originals/felt_boss.png", OURS,
     "#2909 — tools/gen_felt_texture.py --c1/--c2/--c3 navy BOSS_TUNE (72e05c85, #2817)"),
    ("assets/originals/felt_boss.t8", OURS,
     "#2909 — palettised companion of felt_boss.png"),
    ("assets/originals/felt_pack.png", OURS,
     "#2909 — tools/gen_felt_texture.py with the hue-rotated red stops (72e05c85, #2817)"),
    ("assets/originals/felt_pack.t8", OURS,
     "#2909 — palettised companion of felt_pack.png"),
    ("assets/originals/splash_square.png", OURS,
     "#2909 — tools/gen_splash_texture.py --square (CHG-2688); pixel-identical on "
     "regeneration, .t8 byte-identical"),
    ("assets/originals/splash_square.t8", OURS,
     "#2909 — palettised companion of splash_square.png; reproduces byte-identically"),
    ("assets/originals/shop_bg_pattern.png", OURS,
     "#2607 — tools/generate_ui_assets.py; drift-pinned"),
    ("assets/originals/shop_inner_234x150.png", OURS,
     "#2607 — tools/generate_ui_assets.py; drift-pinned"),
    ("assets/originals/expected.sha256", OURS,
     "#2616 — the derivation proof: it names the game-derived set ON PURPOSE, because the set "
     "is no longer in the tree and `make assets-from-game` must reproduce it byte for byte"),
    ("assets/originals/user-provided/*", OURS, "#2607 — policy text only"),
    ("assets/originals/guidb/*.json", OPEN,
     "#2609 §6.2 — derived METADATA (scraper output describing copyrighted screenshots), no "
     "pixels; no rule refuses it and no decision covers it yet"),
    ("assets/runtime/fonts/*", OPEN,
     "#2609 §6.5 — BMFont atlases ours pending licence review; outside the deny set until it closes"),
    (GOLDEN_DIR + "README.md", OURS, "#2607 — harness notes"),
    (GOLDEN_DIR + "golden.json", OURS, "#2607 — harness manifest"),
    (GOLDEN_DIR + "check_distinct.py", OURS, "#2607 — harness helper"),
    (GOLDEN_DIR + "compare_frames.py", OURS, "#2607 — harness helper"),
)

# Files whose job is to name a removed path. Flagging them would report the mechanism as the
# defect, which trains a reader to ignore the section.
REFERENCE_ALLOW: dict[str, str] = {
    "assets/originals/expected.sha256":
        "#2616 — lists the derived set deliberately; it is the recipe, not a stale reference",
}

# Where naming a vanished file is the record's subject rather than a defect (#2611 keeps the
# change records, TAGS.md and CHANGELOG.md as history and publishes them as facts).
HISTORICAL_PREFIXES = ("docs/changes/", "docs/archive/", "docs/audit/")
HISTORICAL_FILES = ("CHANGELOG.md", "TAGS.md", "PROVENANCE.md")

TEXT_SUFFIXES = (".md", ".txt", ".sh", ".py", ".c", ".h", ".json", ".ini", ".yml", ".yaml",
                 ".mk", ".toml", ".cfg", ".fnt", ".love-map", ".gitignore", ".gitattributes")
TEXT_NAMES = ("Makefile", ".gitignore", ".gitattributes", ".editorconfig", ".luacheckrc",
              ".clang-format", ".clang-tidy", ".stylua.toml")

MD_TARGET = re.compile(r"\]\(\s*<?([^)>\s]+)>?(?:\s+\"[^\"]*\")?\s*\)")


# ── git ──────────────────────────────────────────────────────────────────────

def git(repo: Path, *args: str, check: bool = True) -> subprocess.CompletedProcess:
    cp = subprocess.run(["git", "-C", str(repo), *args], capture_output=True, text=True)
    if check and cp.returncode != 0:
        raise Unauditable(f"git {' '.join(args)} failed: {cp.stderr.strip() or cp.stdout.strip()}")
    return cp


def repo_root() -> Path:
    cp = subprocess.run(["git", "rev-parse", "--show-toplevel"], capture_output=True, text=True)
    if cp.returncode != 0:
        raise Unauditable("not in a git checkout; run this from the repository")
    return Path(cp.stdout.strip()).resolve()


def resolve(repo: Path, ref: str) -> str:
    cp = git(repo, "rev-parse", "--verify", "--quiet", f"{ref}^{{commit}}", check=False)
    if cp.returncode != 0 or not cp.stdout.strip():
        raise Unauditable(f"not a ref in this repository: {ref}")
    return cp.stdout.strip()


def blob_at(repo: Path, ref: str, path: str) -> tuple[str, str] | None:
    """(blob sha, text) for `path` at `ref`, or None when it is not there."""
    cp = git(repo, "ls-tree", ref, "--", path, check=False)
    if cp.returncode != 0 or not cp.stdout.strip():
        return None
    fields = cp.stdout.split()
    if len(fields) < 3 or fields[1] != "blob":
        return None
    shown = git(repo, "show", f"{ref}:{path}", check=False)
    if shown.returncode != 0:
        return None
    return fields[2], shown.stdout


# ── the rule table, sourced from the guard ───────────────────────────────────
#
# Parsed once, in scripts/lib/guard_rules.py, because the doc gate needs the same
# answer about a path that is absent by design (`check-doc-index.py`'s ABSENT set
# used to carry a hand-kept mirror of these groups). The parser is imported at the
# top of this file; what stays here is the part that is *this* tool's job — reading
# the guard from a git ref rather than a checkout.


def source_rules(repo: Path, ref: str, rules_ref: str, rules_path: str) -> RuleTable:
    found = blob_at(repo, rules_ref, rules_path)
    if found is None:
        raise Unauditable(
            f"no rule table at {rules_ref}:{rules_path}. The exclusion is the guard's job and "
            f"this script will not restate it — if the guard has not merged to {ref} yet, name "
            f"the branch that carries it with --rules-ref (e.g. --rules-ref "
            f"origin/prototype/2609-guard)")
    blob, text = found
    table = parse_rule_table(text)
    table.source_ref, table.source_blob = rules_ref, blob

    # The guard's own canary, replayed. Both directions: a derived path must be refused, and
    # one of ours must not — the false-positive arm is the one most likely to go wrong.
    guard_rules.assert_canary(table)
    return table


# ── the export itself ────────────────────────────────────────────────────────

@dataclass
class Member:
    path: str
    size: int
    mode: int


def export(repo: Path, sha: str, out: Path) -> list[Member]:
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(suffix=".tar", delete=False) as tf:
        tar_path = Path(tf.name)
    try:
        with open(tar_path, "wb") as fh:
            cp = subprocess.run(["git", "-C", str(repo), "archive", "--format=tar", sha],
                                stdout=fh, stderr=subprocess.PIPE)
        if cp.returncode != 0:
            raise Unauditable(f"git archive {sha} failed: {cp.stderr.decode().strip()}")

        members: list[Member] = []
        special: list[str] = []
        with tarfile.open(tar_path) as tf:
            for m in tf.getmembers():
                if m.isdir():
                    continue
                if not m.isfile():
                    special.append(m.name)
                members.append(Member(m.name, m.size, m.mode))
            tf.extractall(out, filter="data")
    finally:
        tar_path.unlink(missing_ok=True)

    if special:
        raise Unauditable(
            f"the archive carries non-regular members ({', '.join(special[:5])}) — no export "
            f"rule covers a symlink or device, so this tree is unjudged")
    if (out / ".git").exists():
        raise Unauditable(f"{out} contains .git — an export must carry no history")
    return members


def prune_empty_dirs(out: Path) -> list[str]:
    removed: list[str] = []
    for dirpath, dirnames, filenames in os.walk(out, topdown=False):
        p = Path(dirpath)
        if p == out or filenames or dirnames:
            continue
        try:
            p.rmdir()
            removed.append(str(p.relative_to(out)) + "/")
        except OSError:
            pass
    return sorted(removed)


def known_for(path: str) -> tuple[str, str] | None:
    low = path.lower()
    for glob, status, note in KNOWN:
        if fnmatch.fnmatchcase(low, glob.lower()):
            return status, note
    return None


def is_watched(path: str) -> bool:
    low = path.lower()
    return any(low.startswith(prefix) for prefix in WATCHED)


# ── what breaks ──────────────────────────────────────────────────────────────

def is_text(candidate: Path) -> bool:
    if candidate.name in TEXT_NAMES or candidate.suffix.lower() in TEXT_SUFFIXES:
        return True
    return False


def historical(rel: str) -> bool:
    return rel.startswith(HISTORICAL_PREFIXES) or rel in HISTORICAL_FILES


@dataclass
class Ref:
    source: str      # the document doing the naming
    line: int
    target: str      # the removed path named
    kind: str        # "link" (resolves to it) | "mention"
    live: bool


def scan_references(out: Path, removed: list[str]) -> list[Ref]:
    if not removed:
        return []
    removed_set = set(removed)
    by_name: dict[str, list[str]] = {}
    for path in removed:
        by_name.setdefault(path.rsplit("/", 1)[-1].lower(), []).append(path)

    # Longest name first so `Icon0_converted.png` is not reported as `ICON0.png`'s mention.
    name_re = re.compile(
        r"(?<![A-Za-z0-9_.-])(" + "|".join(
            re.escape(n) for n in sorted(by_name, key=len, reverse=True)) + r")(?![A-Za-z0-9_])",
        re.I)

    findings: list[Ref] = []
    for path in sorted(out.rglob("*")):
        if not path.is_file() or not is_text(path):
            continue
        rel = path.relative_to(out).as_posix()
        try:
            text = path.read_text(encoding="utf-8")
        except (UnicodeDecodeError, OSError):
            continue
        if "\x00" in text[:8192]:
            continue
        live = not historical(rel)
        seen: set[tuple[int, str]] = set()

        for lineno, line in enumerate(text.splitlines(), 1):
            # A markdown target that resolves onto a removed path is a broken link, not a mention.
            for target in MD_TARGET.findall(line):
                if "://" in target or target.startswith(("#", "mailto:")):
                    continue
                bare = target.split("#", 1)[0]
                if not bare:
                    continue
                resolved = os.path.normpath(
                    os.path.join(os.path.dirname(rel), bare)).lstrip("./")
                if resolved in removed_set:
                    key = (lineno, resolved)
                    if key not in seen:
                        seen.add(key)
                        findings.append(Ref(rel, lineno, resolved, "link", live))

            if rel in REFERENCE_ALLOW:
                continue
            for name in {m.group(1).lower() for m in name_re.finditer(line)}:
                for target in by_name[name]:
                    key = (lineno, target)
                    if key in seen:
                        continue
                    seen.add(key)
                    findings.append(Ref(rel, lineno, target, "mention", live))
    return findings


def build_inputs(out: Path, removed: set[str]) -> list[tuple[str, int, list[str]]]:
    """Which build inputs now point at nothing: the manifest's `src`s and the derivation proof."""
    rows: list[tuple[str, int, list[str]]] = []
    manifest = out / "assets/manifest.json"
    if manifest.is_file():
        try:
            doc = json.loads(manifest.read_text(encoding="utf-8"))
        except (json.JSONDecodeError, OSError):
            doc = None
        srcs = [t.get("src", "") for t in (doc or {}).get("textures", []) if isinstance(t, dict)]
        rows.append(("assets/manifest.json", len(srcs),
                     [s for s in srcs if s and not (out / s).is_file()]))
    proof = out / "assets/originals/expected.sha256"
    if proof.is_file():
        names = [ln.split(None, 1)[-1].strip() for ln in proof.read_text(encoding="utf-8").splitlines()
                 if ln.strip() and not ln.lstrip().startswith("#")]
        rows.append(("assets/originals/expected.sha256", len(names),
                     [n for n in names if not (out / n).is_file()]))
    return rows


# ── reporting ────────────────────────────────────────────────────────────────

def human(n: int) -> str:
    if n < 1024:
        return f"{n} B"
    if n < 1024 * 1024:
        return f"{n / 1024:.1f} KiB"
    return f"{n / 1048576:.2f} MiB"


def top_level(path: str) -> str:
    return f"{path.split('/', 1)[0]}/" if "/" in path else "(root files)"


def report(sha: str, table: RuleTable, ref_name: str,
           members: list[Member], removed: list[tuple[str, int, Rule | None]],
           kept_goldens: list[tuple[str, int]], findings: list[str], open_paths: list[str],
           pruned: list[str], refs: list[Ref], inputs, out: Path,
           export_ignore: list[str], on_disk: tuple[int, int]) -> tuple[str, int]:
    L: list[str] = []
    add = L.append

    removed_map = {p: (s, r) for p, s, r in removed}
    kept = [m for m in members if m.path not in removed_map]
    kept_bytes = sum(m.size for m in kept)
    removed_bytes = sum(s for _, s, _ in removed)

    add("=" * 78)
    add(f"public tree preview — {ref_name} ({sha[:8]})")
    add("=" * 78)
    add(f"output              {out}")
    add(f"method              git archive {sha[:8]} — no checkout, no .git, no history")
    add(f"rules               {GUARD_PATH} @ {table.source_ref} (blob {table.source_blob[:8]})")
    add(f"                    {len(table.rules)} rule(s), canary replayed: "
        f"{table.canary_hit} refused, {table.canary_miss} left alone")
    add(f"goldens             "
        + ("REFUSED — the arm is live in the rule table" if table.goldens_live
           else "DROPPED — #2617 (adopted 2026-12-03); --keep-goldens restores them"
           if not kept_goldens
           else "KEPT by --keep-goldens — the public tree drops them (#2617)"))
    if export_ignore:
        add(f"export-ignore       {len(export_ignore)} attribute(s) dropped paths before this script saw them:")
        for line in export_ignore:
            add(f"                      {line}")
    add("")

    add(f"files               {len(kept)}")
    add(f"bytes               {human(kept_bytes)}  ({kept_bytes:,} B)")
    add(f"removed             {len(removed)} path(s), {human(removed_bytes)}")
    if len(kept) != on_disk[0] or kept_bytes != on_disk[1]:
        add(f"  !! on disk: {on_disk[0]} files, {human(on_disk[1])} — the archive listing and the "
            f"extracted tree disagree")
    add("")

    add("bytes by top-level directory")
    buckets: dict[str, list[int]] = {}
    for m in kept:
        b = buckets.setdefault(top_level(m.path), [0, 0])
        b[0] += 1
        b[1] += m.size
    for name, (count, size) in sorted(buckets.items(), key=lambda kv: -kv[1][1]):
        share = 100.0 * size / kept_bytes if kept_bytes else 0.0
        add(f"  {name:<22} {count:>6} files  {human(size):>10}  {share:5.1f}%")
    add("")

    add("largest 20 files")
    for m in sorted(kept, key=lambda m: -m.size)[:20]:
        add(f"  {human(m.size):>10}  {m.path}")
    add("")

    if removed:
        add(f"removed — {len(removed)} path(s), {human(removed_bytes)}")
        groups: dict[str, list[int]] = {}
        for path, size, rule in removed:
            g = groups.setdefault(rule.label if rule else "<no rule>", [0, 0])
            g[0] += 1
            g[1] += size
        for label, (count, size) in sorted(groups.items()):
            add(f"  {label:<46} {count:>4}  {human(size):>9}")
        add("")
        for path, size, rule in removed:
            add(f"  {human(size):>9}  {path}")
            add(f"  {'':>9}  rule={rule.klass if rule else '?'} {rule.label if rule else '<no rule>'}")
        add("")

    if kept_goldens:
        d_bytes = sum(s for _, s in kept_goldens)
        add(f"NOT removed — goldens, {len(kept_goldens)} file(s), {human(d_bytes)} — "
            f"kept by --keep-goldens")
        add("  #2617 adopted 'keep the harness and the map, drop the frames' (2026-12-03). The")
        add("  68 captured frames are framebuffer dumps of the port drawing game-derived art, so")
        add("  they do not publish; the harness (README.md, check_distinct.py, compare_frames.py)")
        add("  and golden.json do. This export kept them because --keep-goldens was passed — that")
        add("  is the private tree, whose local pixel gate needs the frames. Drop the flag to see")
        add("  the public shape.")
        add("")

    if open_paths:
        add(f"passing, with an open decision attached — {len(open_paths)} path(s)")
        by_note: dict[str, list[str]] = {}
        for path in open_paths:
            note = (known_for(path) or (OURS, "<unrecorded>"))[1]
            by_note.setdefault(note, []).append(path)
        for note, paths in sorted(by_note.items()):
            add(f"  {note}")
            for path in paths:
                add(f"    {path}")
        add("")

    if pruned:
        add(f"empty directories pruned — {len(pruned)} (git tracks no directory, so the export "
            f"must not either)")
        for path in pruned:
            add(f"  {path}")
        add("")

    if inputs:
        add("build inputs that now point at nothing")
        for source, total, missing in inputs:
            if missing:
                add(f"  {source} — {len(missing)} of {total} entries")
                for path in missing[:8]:
                    add(f"    {path}")
                if len(missing) > 8:
                    add(f"    … {len(missing) - 8} more")
            else:
                add(f"  {source} — {total} entries, all resolvable")
        add("")

    broken_links = [r for r in refs if r.kind == "link" and r.live]
    broken_mentions = [r for r in refs if r.kind == "mention" and r.live]
    history = [r for r in refs if not r.live]

    def grouped(rows: list[Ref], cap: int = 12) -> list[str]:
        """One line per document, so a 40-hit doc does not hide the other 20 documents."""
        by_source: dict[str, list[int]] = {}
        for r in rows:
            by_source.setdefault(r.source, []).append(r.line)
        out: list[str] = []
        for source, lines in sorted(by_source.items(), key=lambda kv: (-len(kv[1]), kv[0])):
            shown = ", ".join(str(n) for n in lines[:cap])
            more = f", … {len(lines) - cap} more" if len(lines) > cap else ""
            out.append(f"    {source} — {len(lines)} line(s): {shown}{more}")
        return out

    add(f"references to removed paths — {len(refs)} line(s) in "
        f"{len({r.source for r in refs})} document(s)")
    if broken_links:
        add(f"  BROKEN LINK (live document, target resolves onto a removed path) — {len(broken_links)}")
        for r in sorted(broken_links, key=lambda r: (r.source, r.line)):
            add(f"    {r.source}:{r.line}: {r.target}")
    if broken_mentions:
        add(f"  LIVE MENTION (a live document names a removed path) — {len(broken_mentions)}")
        in_docs = [r for r in broken_mentions if r.source.endswith(".md")]
        in_code = [r for r in broken_mentions if not r.source.endswith(".md")]
        if in_docs:
            add("    in documents — the page names a file the tree no longer carries")
            L.extend(grouped(in_docs))
        if in_code:
            add("    in code and build — the runtime/derivation contract (#2616): the paths are")
            add("    supplied from a local copy, so a hit here is expected rather than broken, and")
            add("    the entry is listed so the expectation stays visible")
            L.extend(grouped(in_code))
    if history:
        add(f"  historical (change record / archive / changelog — naming the file is the point) — {len(history)}")
        L.extend(grouped(history))
    if not refs:
        add("  none")
    add("")

    if findings:
        add(f"FINDINGS — {len(findings)} path(s) under a guarded directory that nothing classifies")
        add("  A finding is not removed and not passed: it is the list a human has to read before")
        add("  this tree publishes. Add a rule to the guard or a verdict to #2607's table.")
        for path in findings:
            add(f"    {path}")
        add("")
    else:
        add("findings            none — every path under a guarded directory is classified")
        add("")

    verdict, code = "ok — nothing unclassified, nothing live points at a removed path", 0
    if findings or broken_links:
        parts = []
        if findings:
            parts.append(f"{len(findings)} unclassified path(s)")
        if broken_links:
            parts.append(f"{len(broken_links)} broken link(s) in a live document")
        verdict = f"findings — {' and '.join(parts)}; the tree is written and is not publishable as it stands"
        code = 1
    elif broken_mentions:
        verdict = "ok — findings none; live documents name removed paths (listed above, no link breaks)"

    add("verdict             " + verdict)
    return "\n".join(L), code


# ── main ─────────────────────────────────────────────────────────────────────

def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(
        description="export the tree that would be published from a ref, and report what is in it")
    ap.add_argument("ref", nargs="?", default="origin/main", help="ref to export (default origin/main)")
    ap.add_argument("out", nargs="?", help="output directory (must be absent or empty)")
    ap.add_argument("--keep-goldens", action="store_true",
                    help="keep the 68 tests/integration/golden/ frames. Dropping them is the "
                         "default: #2617 (adopted 2026-12-03, keep the harness and the map, "
                         "drop the frames) decided the frames do not publish. This flag exists "
                         "for a private tree, whose local pixel gate needs them")
    ap.add_argument("--drop-goldens", action="store_true", help=argparse.SUPPRESS)
    ap.add_argument("--rules-ref", default=None,
                    help=f"ref carrying {GUARD_PATH} (default: the exported ref)")
    ap.add_argument("--rules-path", default=GUARD_PATH, help=f"the guard script (default {GUARD_PATH})")
    ap.add_argument("--no-references", action="store_true", help="skip the reference scan")
    ap.add_argument("--manifest", default=None, help="also write the report to this file")
    ap.add_argument("--list-rules", action="store_true", help="print the sourced rule table and exit")
    ap.add_argument("--force", action="store_true", help="allow writing into a non-empty directory")
    args = ap.parse_args(argv)

    if args.drop_goldens and args.keep_goldens:
        print("export_public_tree: --drop-goldens and --keep-goldens are opposites", file=sys.stderr)
        return 2
    if args.drop_goldens:
        print("export_public_tree: note: dropping the frames is the default now (#2617, "
              "adopted 2026-12-03); --drop-goldens is kept as a no-op for older scripts",
              file=sys.stderr)
    keep_goldens = args.keep_goldens

    try:
        repo = repo_root()
        rules_ref = args.rules_ref or args.ref
        table = source_rules(repo, args.ref, rules_ref, args.rules_path)

        if args.list_rules:
            print(f"rules: {args.rules_path} @ {rules_ref} (blob {table.source_blob[:8]})")
            for rule in sorted(table.rules, key=lambda r: r.pattern):
                print(f"  {rule.klass:<10} {rule.pattern:<44} {rule.label}")
            print(f"\ngoldens: {'LIVE in the table' if table.goldens_live else 'dropped by default — #2617 (adopted 2026-12-03); --keep-goldens restores them'}")
            for rule in table.deferred:
                print(f"  {rule.klass:<10} {rule.pattern:<44} {rule.label} (deferred)")
            print(f"\ncanary: {table.canary_hit} -> refused, {table.canary_miss} -> left alone")
            return 0

        if not args.out:
            print("export_public_tree: need an output directory (or --list-rules)", file=sys.stderr)
            return 2
        if not table.rules:
            raise Unauditable("the rule table is empty")
        if not keep_goldens and not (table.deferred or table.goldens_live):
            raise Unauditable(
                "no goldens arm to source: neither live nor commented in the rule table. Refusing "
                "to invent one — the group is #2617's, and a guessed glob here would either "
                "under-refuse or take the harness with the record")

        sha = resolve(repo, args.ref)
        out = Path(args.out).expanduser().resolve()
        if out == repo or out == repo.parent:
            raise Unauditable(f"refusing to write the export over {out}")
        if (out / ".git").exists():
            raise Unauditable(f"{out} is a git checkout — refusing to write over it")
        if out.exists() and any(out.iterdir()) and not args.force:
            raise Unauditable(f"{out} is not empty — pass --force to replace its contents")

        export_ignore = []
        attrs = blob_at(repo, sha, ".gitattributes")
        if attrs:
            export_ignore = [ln.strip() for ln in attrs[1].splitlines()
                             if "export-ignore" in ln and not ln.lstrip().startswith("#")]

        if out.exists() and any(out.iterdir()):
            for child in out.iterdir():
                shutil.rmtree(child) if child.is_dir() else child.unlink()

        members = export(repo, sha, out)

        removed: list[tuple[str, int, Rule | None]] = []
        kept_goldens: list[tuple[str, int]] = []
        findings: list[str] = []
        open_paths: list[str] = []

        for m in members:
            rule = table.classify(m.path, include_deferred=True)
            if rule is not None:
                # A path the deferred arm names is classified — held at the door, not unknown.
                if (keep_goldens and not table.goldens_live
                        and m.path.startswith(GOLDEN_DIR)):
                    kept_goldens.append((m.path, m.size))
                    continue
                removed.append((m.path, m.size, rule))
                continue
            if is_watched(m.path):
                known = known_for(m.path)
                if known is None:
                    findings.append(m.path)
                elif known[0] == OPEN:
                    open_paths.append(m.path)

        for path, _, _ in removed:
            (out / path).unlink(missing_ok=True)
        pruned = prune_empty_dirs(out)

        on_disk_files = [p for p in out.rglob("*") if p.is_file()]
        on_disk = (len(on_disk_files), sum(p.stat().st_size for p in on_disk_files))

        removed_paths = [p for p, _, _ in removed]
        refs = [] if args.no_references else scan_references(out, removed_paths)
        inputs = build_inputs(out, set(removed_paths))

        text, code = report(
            sha, table, args.ref, members, removed, kept_goldens, findings,
            open_paths, pruned, refs, inputs, out, export_ignore, on_disk)
        print(text)
        if args.manifest:
            Path(args.manifest).write_text(text + "\n", encoding="utf-8")
        return code
    except Unauditable as exc:
        print(f"🛑 export_public_tree: {exc}", file=sys.stderr)
        print("   could-not-audit — no tree was published from this run.", file=sys.stderr)
        return 2
    except KeyboardInterrupt:
        return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
