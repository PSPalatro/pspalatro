#!/usr/bin/env python3
"""first_commit.py — build and verify one of the two candidate first public commits (#2613).

THE QUESTION
#2613 is choosing between two ways to publish this repository:

  squash   one root commit whose tree is `git archive <ref>`. No history exists to
           carry anything; the guarantee is structural, not a promise.
  curated  the ref's real history, rewritten with `git filter-repo` to drop every
           game-derived path and the commits that carried them. The guarantee is a
           measurement over the surviving object graph, because a rewrite can leave a
           blob reachable from an old commit or a tag.

Both modes end with the same three checks, which are the point of the ticket:

  1. no excluded path in the tree (`git ls-files`, classified by the guard's rules);
  2. no excluded blob anywhere in the object graph (`git rev-list --objects --all`),
     and the game archive's own sha256 absent from every blob in the repository;
  3. `git log --all -- 'Balatro V0.11/game.love' 'game_unpacked/*' '*.love'
     'assets/originals/atlases/*'` returns nothing.

WHY THE PATH CHECK IS NOT JUST `rev-list --objects`
`rev-list --objects` prints one path per object. When the same bytes have two names — which
is exactly what happened to the extracted game, first `game_love/back.lua`, later
`game_unpacked/back.lua` — only the first name is printed, and a filter built from that list
leaves the second one behind. So the path universe is read from `git log --raw -m` (every
name every blob ever had), and `rev-list --objects --all` is kept for the object count and
the reachability check. The first curated run of this tool failed on precisely this, with
`game_unpacked/` surviving while the report said the path was gone.

WHERE THE RULES COME FROM
The path deny list is not restated here. `scripts/check-no-game-assets.sh` is the
authority (#2609), and `scripts/lib/guard_rules.py` parses its `classify()` arms; this
tool imports that parser and replays the guard's own canary, so a table that has stopped
matching is exit 2, not a clean report. A second, documented table covers history-only
material the current guard cannot see: the extracted game tree (`game_love/`,
`game_unpacked/`), the `.love` archives, compiled game binaries, and the retired art and
capture directories from before the exclusion landed. Those paths no longer exist in the
tip, so the working-tree guard has no opinion about them; the object graph does. The guard
is consulted first and wins wherever it has an answer; the history table is a fallback for
names the tip no longer carries, not a second verdict on today's tree.

WHAT THIS TOOL DOES NOT DECIDE
  * #2617 (the 68 golden frames). It drops them by default, exactly as
    tools/export_public_tree.py does: the decision adopted 2026-12-03 keeps the harness and
    the map and drops the frames, so the safe shape needs no flag. `--keep-goldens` builds
    the private shape, whose local pixel gate needs the frames; the plan names which one it
    would write. Their history is 131.7 MiB across re-recording commits, so the report names
    that cost rather than hiding it.
  * Whether the result *should* be published, and where. This writes a local directory;
    it creates no GitHub repository and pushes nothing.

USAGE
    tools/first-commit.sh --mode squash  --out /tmp/first-squash            # dry run
    tools/first-commit.sh --mode squash  --out /tmp/first-squash --apply
    tools/first-commit.sh --mode curated --out /tmp/first-curated --ref origin/main --apply
    tools/first-commit.sh --mode curated --out /tmp/first-curated --keep-goldens --apply

The ref defaults to `HEAD`; `--out` must be absent or empty (or `--force` is passed).
Dry-run prints the plan and writes nothing.

EXIT (the repo's three-outcome contract, scripts/lib/verdict.sh)
    0  ok               the repository was built and every check passed
    1  findings         it was built, but an excluded path, blob, archive hash or log
                        entry survived, or the tip tree differs from the planned tree
    2  could-not-audit  nothing was built: no rule table, broken canary, bad output path,
                        no git-filter-repo, or the source ref does not resolve
"""

from __future__ import annotations

import argparse
import fnmatch
import hashlib
import os
import shutil
import subprocess
import sys
import tarfile
import tempfile
from dataclasses import dataclass
from pathlib import Path
from typing import Iterable

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scripts" / "lib"))
import guard_rules  # noqa: E402  (the one parser both gates use)
from guard_rules import RuleTable, Unauditable, parse_rule_table  # noqa: E402

GUARD_PATH = "scripts/check-no-game-assets.sh"
DEFAULT_MESSAGE = "Initial public commit"

# The log pathspec the ticket names, verbatim.
LOG_PATHSPEC = (
    "Balatro V0.11/game.love",
    "game_unpacked/*",
    "*.love",
    "assets/originals/atlases/*",
)

# History-only exclusions. Each is lowercased and matched with bash-case semantics
# (`*` crosses `/`, case-insensitive), the same direction as the guard. The reason is
# printed beside the rule so a reviewer can disagree with an entry instead of trusting it.
#
# These are not a second copy of the guard: they name paths the guard cannot see because
# they left the tip before the guard landed. Every entry is either the licensed game
# itself, an extraction of it, a derived art tree, or a capture of the port drawing it.
HISTORY_RULES: tuple[tuple[str, str], ...] = (
    ("*.love", "the licensed game archive, at any path (#2609/#2607)"),
    ("*.vpk", "a packaged build of the licensed game"),
    ("game_love/*", "the extracted game tree: Lua, fonts, sounds, textures"),
    ("game_unpacked/*", "the extracted game tree as early commits named it"),
    ("balatro_v011_extracted/*", "a full extracted copy of the game under a historical name"),
    ("balatro v0.11/*", "the full game copy under its version directory"),
    ("balatro", "the compiled licensed game at the repo root"),
    ("build/*", "build output; no build/ path is tracked at the tip"),
    ("module/*", "PSP binaries copied out of the game's VPK"),
    ("sce_sys/*", "the game's livearea metadata and images"),
    ("deploy/*", "a deploy tree from before build/deploy was ignored"),
    ("shopsignanimation.png", "a game texture at the repo root"),
    ("shop.png", "a captured gameplay screen at the repo root"),
    ("ingame.png", "a captured gameplay screen at the repo root"),
    ("substage.png", "a captured gameplay screen at the repo root"),
    ("blindchips.png", "a game texture at the repo root"),
    ("~/*", "an accidentally committed local PPSSPP path"),
    ("icon0.png", "the press-kit icon at its pre-#1858 root path"),
    ("pic1.png", "the press-kit splash at its pre-#1858 root path"),
    ("icon0_converted.png", "the press-kit icon at its pre-#1858 root path"),
    ("pic1_converted.png", "the press-kit splash at its pre-#1858 root path"),
    ("assets/balatro-*", "derived card/UI/sound/font/shaders from the game"),
    ("assets/editions.png", "the old root copies of the edition art"),
    ("assets/textures/*", "the retired game texture set"),
    ("assets/atlases/*", "the retired game atlas tiles"),
    ("assets/out/*", "derived third-party output"),
    ("third_party/*", "third-party game reference material"),
    ("assets/wallpapers/*", "game wallpapers and menu art"),
    ("assets/backgrounds/*", "game background art"),
    ("assets/originals/bg_*.png", "game background art, before the exclusion landed"),
    ("assets/atlas/*", "the retired UI atlas derived from game art"),
    ("assets/bg_*.png", "game background screens"),
    ("assets/shop.png", "a captured gameplay screen"),
    ("assets/ingame.png", "a captured gameplay screen"),
    ("assets/substage.png", "a captured gameplay screen"),
    ("assets/ui_db/*", "retired UI database; its jpgs are gameplay captures"),
    ("assets/anim_frames.bin", "generated animation frames"),
    ("src/generated/*", "generated atlas carrays (197.8 MiB across history)"),
    ("docs/screenshots/*", "captured gameplay screenshots"),
    ("docs/shop.png", "a captured gameplay screen at the docs root"),
    ("docs/ingame.png", "a captured gameplay screen at the docs root"),
    ("docs/substage.png", "a captured gameplay screen at the docs root"),
    ("test-output/*", "captured screenshots and performance runs"),
    ("tests/test_results.json", "test output committed at the repo root"),
    ("media/*", "game artwork, captures and press images (the whole dir is gone)"),
    ("eboot.bin", "compiled build artefact"),
)

# Paths the history table would otherwise take, but that are ours and tracked at the
# tip. Keeping them means the curated tree is the same tree as the squash tree; the
# directory name is game-ish, the file is a warning not to commit the game.
KEEP_HISTORY: tuple[str, ...] = ("balatro v0.11/readme.md",)

MEDIA_SUFFIXES = (
    ".png", ".jpg", ".jpeg", ".webp", ".gif", ".bmp", ".raw",
    ".ogg", ".wav", ".mp3", ".ttf", ".otf", ".love", ".ppst", ".bin",
)


@dataclass(frozen=True)
class Excluded:
    path: str
    reason: str
    klass: str


# ── subprocess helpers ───────────────────────────────────────────────────────

def run(cmd: list[str], cwd: Path | None = None, *, text: bool = True,
        env: dict[str, str] | None = None, check: bool = True) -> subprocess.CompletedProcess:
    return subprocess.run(
        cmd, cwd=str(cwd) if cwd else None, text=text, capture_output=True,
        env=env, check=check)


def repo_root() -> Path:
    p = run(["git", "rev-parse", "--show-toplevel"])
    if p.returncode != 0:
        raise Unauditable("not inside a git repository")
    return Path(p.stdout.strip())


def resolve(repo: Path, ref: str) -> str:
    p = run(["git", "-C", str(repo), "rev-parse", "--verify", f"{ref}^{{commit}}"])
    if p.returncode != 0:
        raise Unauditable(f"not a commit: {ref}")
    return p.stdout.strip()


def source_rules(repo: Path, sha: str) -> RuleTable:
    p = run(["git", "-C", str(repo), "show", f"{sha}:{GUARD_PATH}"])
    if p.returncode != 0:
        raise Unauditable(
            f"no rule table at {sha[:8]}:{GUARD_PATH}. The exclusion is the guard's job; "
            "this tool refuses to invent a path list")
    table = parse_rule_table(p.stdout)
    table.source_ref = sha
    blob = run(["git", "-C", str(repo), "rev-parse", f"{sha}:{GUARD_PATH}"]).stdout.strip()
    table.source_blob = blob
    guard_rules.assert_canary(table)
    return table


# ── reading an object graph ──────────────────────────────────────────────────

def object_paths(repo: Path, rev: str) -> list[tuple[str, str]]:
    """(object id, path) for every object reachable from `rev`; path is '' for commits/tags."""
    p = run(["git", "-c", "core.quotePath=false", "-C", str(repo),
             "rev-list", "--objects", rev])
    out: list[tuple[str, str]] = []
    for line in p.stdout.splitlines():
        if not line:
            continue
        oid, _, path = line.partition(" ")
        out.append((oid, path))
    return out


def history_paths(repo: Path, rev: str) -> list[str]:
    """Every path that ever existed in `rev`'s history, including deleted ones.

    `git rev-list --objects` prints one path per object: when a rename gives the same
    blob two names, only the first is printed.  That is exactly how `game_unpacked/`
    survived a filter built from it — the bytes were also `game_love/back.lua`.  The
    log's raw path list has no such dedup.
    """
    p = run(["git", "-c", "core.quotePath=false", "-C", str(repo), "log", rev,
             "--pretty=format:", "--name-only", "--no-renames", "-m", "--root"])
    return sorted({ln for ln in p.stdout.splitlines() if ln})


def raw_blob_paths(repo: Path, rev: str) -> list[tuple[str, str]]:
    """(blob object id, path) for every blob a commit added, modified or deleted.

    Both sides of a raw patch are returned, so a blob's last pre-deletion id is not
    lost.  Like history_paths(), this sees every name a blob ever had.
    """
    p = run(["git", "-c", "core.quotePath=false", "-C", str(repo), "log", rev, "--raw",
             "-m", "--no-abbrev", "--no-renames", "--format="])
    out: list[tuple[str, str]] = []
    for line in p.stdout.splitlines():
        if not line.startswith(":"):
            continue
        meta, _, path = line.partition("\t")
        fields = meta[1:].split()
        if len(fields) < 5:
            continue
        old, new = fields[2], fields[3]
        for oid in (old, new):
            if oid and set(oid) != {"0"}:
                out.append((oid, path))
    return out


def object_sizes(repo: Path, oids: Iterable[str]) -> dict[str, int]:
    uniq = sorted(set(oids))
    if not uniq:
        return {}
    # cat-file --batch-check reads stdin, so feed it explicitly rather than through run().
    proc = subprocess.run(
        ["git", "-C", str(repo), "cat-file", "--batch-check=%(objectname) %(objecttype) %(objectsize)"],
        input="\n".join(uniq) + "\n", text=True, capture_output=True, check=True)
    sizes: dict[str, int] = {}
    for line in proc.stdout.splitlines():
        parts = line.split()
        if len(parts) >= 3 and parts[1] == "blob":
            sizes[parts[0]] = int(parts[2])
    return sizes


def blob_sha256(repo: Path, oid: str) -> str:
    p = subprocess.run(["git", "-C", str(repo), "cat-file", "blob", oid],
                       stdout=subprocess.PIPE, check=True)
    return hashlib.sha256(p.stdout).hexdigest()


def hash_all_blobs(repo: Path) -> tuple[dict[str, str], int, int]:
    """sha256 of every blob object in the repository, including unreachable ones.

    Returns (sha256 -> object id, blob count, bytes hashed). `--batch-all-objects`
    includes objects no ref can reach, which is the point: a pruned history that left
    a pack behind is still a history that carries the art.
    """
    proc = subprocess.Popen(
        ["git", "-C", str(repo), "cat-file", "--batch-all-objects", "--batch"],
        stdout=subprocess.PIPE)
    assert proc.stdout is not None
    found: dict[str, str] = {}
    blobs = 0
    total = 0
    try:
        while True:
            header = proc.stdout.readline()
            if not header:
                break
            parts = header.split()
            if len(parts) != 3:
                raise Unauditable(f"unexpected cat-file header: {header!r}")
            oid, typ, size_s = parts[0].decode(), parts[1].decode(), int(parts[2])
            remaining = size_s
            if typ == "blob":
                h = hashlib.sha256()
                blobs += 1
                total += size_s
                while remaining:
                    chunk = proc.stdout.read(min(1 << 20, remaining))
                    if not chunk:
                        raise Unauditable("cat-file stream ended inside a blob")
                    h.update(chunk)
                    remaining -= len(chunk)
                found[h.hexdigest()] = oid
            else:
                while remaining:
                    chunk = proc.stdout.read(min(1 << 20, remaining))
                    if not chunk:
                        raise Unauditable("cat-file stream ended inside an object")
                    remaining -= len(chunk)
            proc.stdout.read(1)  # the newline after the object's content
    finally:
        proc.stdout.close()
        rc = proc.wait()
    if rc != 0:
        raise Unauditable(f"cat-file --batch-all-objects exited {rc}")
    return found, blobs, total


def archive_hashes(repo: Path, sha: str) -> dict[str, tuple[str, str]]:
    """sha256 -> (object id, path) for every .love archive in the source history."""
    out: dict[str, tuple[str, str]] = {}
    for oid, path in raw_blob_paths(repo, sha):
        if path.lower().endswith(".love"):
            out.setdefault(blob_sha256(repo, oid), (oid, path))
    return out


def excluded_blob_ids(repo: Path, sha: str, table: RuleTable, keep_goldens: bool
                      ) -> set[str]:
    """Every non-empty blob id the table refuses by path anywhere in `sha`'s history."""
    ids: set[str] = set()
    for oid, path in raw_blob_paths(repo, sha):
        if path and classify(path, table, keep_goldens) is not None:
            ids.add(oid)
    sizes = object_sizes(repo, ids)
    # The empty blob is shared by every empty file and carries nothing; refusing it
    # would report a "surviving blob" for a kept empty file and say nothing true.
    return {oid for oid in ids if sizes.get(oid, 0) > 0}


# ── classification ───────────────────────────────────────────────────────────

def classify(path: str, table: RuleTable, keep_goldens: bool) -> Excluded | None:
    hit = table.classify(path, include_deferred=not keep_goldens)
    if hit is not None:
        return Excluded(path, hit.label, hit.klass)
    low = path.lower()
    if low in KEEP_HISTORY:
        return None
    for pattern, reason in HISTORY_RULES:
        if fnmatch.fnmatchcase(low, pattern):
            return Excluded(path, reason, "HISTORY")
    return None


def collect_excluded(repo: Path, sha: str, table: RuleTable, keep_goldens: bool
                     ) -> tuple[dict[str, Excluded], dict[str, int]]:
    """Every distinct path (and its largest blob) the table refuses in the source history."""
    paths: dict[str, Excluded] = {}
    for path in history_paths(repo, sha):
        hit = classify(path, table, keep_goldens)
        if hit is not None:
            paths[path] = hit
    sizes = object_sizes(repo, [oid for oid, path in raw_blob_paths(repo, sha)
                                if path in paths])
    return paths, sizes


def tree_paths(repo: Path, rev: str) -> list[str]:
    p = run(["git", "-C", str(repo), "ls-tree", "-r", "--name-only", rev])
    return [ln for ln in p.stdout.splitlines() if ln]


def indexed_paths(repo: Path) -> list[str]:
    p = run(["git", "-C", str(repo), "ls-files", "-z"], text=False)
    return [x.decode() for x in p.stdout.split(b"\0") if x]


# ── building ─────────────────────────────────────────────────────────────────

def extract_archive(repo: Path, sha: str, out: Path) -> int:
    out.mkdir(parents=True, exist_ok=False)
    fd, tar_name = tempfile.mkstemp(prefix="first-commit-", suffix=".tar")
    os.close(fd)
    tar_path = Path(tar_name)
    try:
        p = subprocess.run(["git", "-C", str(repo), "archive", "--format=tar", sha],
                           stdout=tar_path.open("wb"), stderr=subprocess.PIPE)
        if p.returncode != 0:
            raise Unauditable(f"git archive failed: {p.stderr.decode().strip()}")
        count = 0
        with tarfile.open(tar_path) as tf:
            for m in tf.getmembers():
                if m.name == ".git" or m.name.startswith(".git/"):
                    raise Unauditable("the archive carries a .git entry — refusing to build from it")
                if not (m.isfile() or m.isdir()):
                    raise Unauditable(f"non-regular archive member: {m.name} ({m.type!r})")
                count += 1
            tf.extractall(out, filter="data")
        return count
    finally:
        tar_path.unlink(missing_ok=True)


def remove_paths(out: Path, paths: Iterable[str]) -> None:
    """Remove the given repo-relative paths from an extracted tree and prune empty dirs."""
    for rel in paths:
        target = out / rel
        if target.is_file() or target.is_symlink():
            target.unlink()
    for root, dirs, _ in os.walk(out, topdown=False):
        for d in dirs:
            p = Path(root) / d
            try:
                p.rmdir()
            except OSError:
                pass


def init_repo(out: Path) -> None:
    run(["git", "-C", str(out), "init", "-q", "-b", "main"])
    run(["git", "-C", str(out), "config", "core.autocrlf", "false"])


def commit_squash(repo: Path, sha: str, out: Path, message: str) -> None:
    name = run(["git", "-C", str(repo), "log", "-1", "--format=%an", sha]).stdout.strip()
    email = run(["git", "-C", str(repo), "log", "-1", "--format=%ae", sha]).stdout.strip()
    date = run(["git", "-C", str(repo), "log", "-1", "--format=%aI", sha]).stdout.strip()
    env = os.environ.copy()
    env.update({
        "GIT_AUTHOR_NAME": name, "GIT_AUTHOR_EMAIL": email, "GIT_AUTHOR_DATE": date,
        "GIT_COMMITTER_NAME": name, "GIT_COMMITTER_EMAIL": email, "GIT_COMMITTER_DATE": date,
    })
    run(["git", "-C", str(out), "add", "-A", "-f"], env=env)
    run(["git", "-C", str(out), "-c", "commit.gpgsign=false", "commit", "-q", "-m", message], env=env)


def filter_repo(out: Path, paths: list[str], drop_file: Path, ref: str) -> None:
    if not shutil.which("git-filter-repo"):
        raise Unauditable("git-filter-repo is not on PATH; curated mode refuses to guess an equivalent")
    drop_file.write_text(
        "# first-commit.sh — paths removed from every commit\n"
        + "".join(f"literal:{p}\n" for p in sorted(paths)), encoding="utf-8")
    p = run(["git", "-C", str(out), "filter-repo", "--force", "--refs", ref,
             "--invert-paths", "--paths-from-file", str(drop_file)], check=False)
    if p.returncode != 0:
        raise Unauditable(f"git-filter-repo failed:\n{p.stderr or p.stdout}")


def build_curated(repo: Path, ref: str, sha: str, out: Path, drop: list[str],
                  drop_file: Path) -> None:
    out.mkdir(parents=True, exist_ok=False)
    init_repo(out)
    p = run(["git", "-C", str(out), "fetch", "--no-tags", str(repo),
             f"{ref}:refs/remotes/public/main"], check=False)
    if p.returncode != 0:
        raise Unauditable(f"cannot fetch {ref} into the output repository: {p.stderr.strip()}")
    run(["git", "-C", str(out), "checkout", "-q", "-B", "main", "refs/remotes/public/main"])
    run(["git", "-C", str(out), "update-ref", "-d", "refs/remotes/public/main"], check=False)
    run(["git", "-C", str(out), "remote", "remove", "origin"], check=False)
    filter_repo(out, drop, drop_file, "refs/heads/main")
    run(["git", "-C", str(out), "checkout", "-q", "--force", "main"], check=False)
    shutil.rmtree(out / ".git" / "filter-repo", ignore_errors=True)
    # filter-repo repacks; do it once more so no unreachable original pack is left behind.
    run(["git", "-C", str(out), "reflog", "expire", "--expire=now", "--all"], check=False)
    run(["git", "-C", str(out), "gc", "--prune=now", "--quiet"], check=False)


# ── verification ─────────────────────────────────────────────────────────────

def du_kib(path: Path) -> int:
    p = run(["du", "-sk", str(path)])
    return int(p.stdout.split()[0])


def permitted_blob_ids(repo: Path, table: RuleTable, keep_goldens: bool) -> set[str]:
    """Blob ids reachable through a path the table permits, at any commit.

    A blob shared with a permitted path is permitted content, even if an old excluded
    path also carried it: `assets/settings.ini` is a build input, while a game copy once
    held the same bytes.  What must not survive is a blob reachable *only* through
    excluded or retired paths.
    """
    ids: set[str] = set()
    for oid, path in raw_blob_paths(repo, "--all"):
        if path and classify(path, table, keep_goldens) is None:
            ids.add(oid)
    return ids


def verify(out: Path, table: RuleTable, keep_goldens: bool,
           archives: dict[str, tuple[str, str]], excluded_oids: set[str]
           ) -> tuple[list[str], dict[str, object]]:
    findings: list[str] = []

    files = indexed_paths(out)
    tree_refused = [(p, classify(p, table, keep_goldens)) for p in files]
    tree_refused = [(p, h) for p, h in tree_refused if h is not None]
    for path, hit in tree_refused:
        findings.append(f"tree carries refused path: {path} ({hit.reason})")

    rows = object_paths(out, "--all")
    all_paths = history_paths(out, "--all")
    obj_refused = []
    for path in all_paths:
        hit = classify(path, table, keep_goldens)
        if hit is not None:
            obj_refused.append((path, hit))
            findings.append(f"object graph carries refused path: {path} ({hit.reason})")

    # For each blob the source table refused by path, prove no object survives — even
    # under a different name.  A blob also reachable from a permitted path is permitted
    # content (see permitted_blob_ids); anything else is a finding.
    surviving_ids = {oid for oid, _ in rows}
    permitted = permitted_blob_ids(out, table, keep_goldens)
    shared_all = excluded_oids & surviving_ids
    shared = sorted(shared_all - permitted)
    for oid in shared:
        findings.append(f"blob from an excluded path survives: {oid[:12]}")

    blob_hashes, blob_count, blob_bytes = hash_all_blobs(out)
    archive_hits = [d for d in archives if d in blob_hashes]
    archive_oids_present = {d for d, (oid, _) in archives.items() if oid in surviving_ids}
    for digest in archive_oids_present:
        oid, path = archives[digest]
        findings.append(f"archive blob object survives: {oid} ({path})")
    for digest in archive_hits:
        oid, path = archives[digest]
        findings.append(
            f"archive sha256 survives among blobs: {digest[:16]}… ({path}, object {oid[:8]})")

    log_cmd = ["git", "-C", str(out), "log", "--all", "--format=%H", "--", *LOG_PATHSPEC]
    p = run(log_cmd)
    log_lines = [ln for ln in p.stdout.splitlines() if ln]
    if log_lines:
        findings.append(f"git log --all over the ticket's pathspec returned {len(log_lines)} commit(s)")
    # The extracted tree is not in the ticket's literal pathspec; check it too.
    p2 = run(["git", "-C", str(out), "log", "--all", "--format=%H", "--", "game_love/*", "game_unpacked/*"])
    log_game_love = [ln for ln in p2.stdout.splitlines() if ln]
    if log_game_love:
        findings.append(f"git log --all over game_love/* game_unpacked/* returned {len(log_game_love)} commit(s)")

    stats: dict[str, object] = {
        "files": len(files),
        "tree_refused": len(tree_refused),
        "objects": len(rows),
        "obj_paths": len(all_paths),
        "obj_refused": len(obj_refused),
        "excluded_oids": len(excluded_oids),
        "shared_oids": len(shared),
        "shared_permitted": len(shared_all & permitted),
        "permitted_oids": len(permitted),
        "blobs": blob_count,
        "blob_bytes": blob_bytes,
        "archive_hits": len(set(archive_hits) | archive_oids_present),
        "archive_present": set(archive_hits) | archive_oids_present,
        "log": len(log_lines),
        "log_game_love": len(log_game_love),
        "log_cmd": log_cmd,
    }
    return findings, stats


def largest_blobs(out: Path, limit: int = 10) -> list[tuple[int, str]]:
    rows = object_paths(out, "--all")
    sizes = object_sizes(out, [oid for oid, path in rows if path])
    best: dict[str, tuple[int, str]] = {}
    for oid, path in rows:
        if not path or oid not in sizes:
            continue
        if oid not in best or sizes[oid] > best[oid][0]:
            best[oid] = (sizes[oid], path)
    ranked = sorted(best.values(), reverse=True)
    return ranked[:limit]


def media_totals(out: Path) -> tuple[int, int]:
    rows = object_paths(out, "--all")
    seen: dict[str, tuple[int, str]] = {}
    sizes = object_sizes(out, [oid for oid, path in rows if path])
    for oid, path in rows:
        if not path or oid not in sizes:
            continue
        if path.lower().endswith(MEDIA_SUFFIXES):
            seen[oid] = (sizes[oid], path)
    return len(seen), sum(s for s, _ in seen.values())


# ── report ───────────────────────────────────────────────────────────────────

def fmt_mib(n: int) -> str:
    return f"{n / 1048576:.2f} MiB"


def print_plan(mode: str, ref: str, sha: str, out: Path, source_commits: int,
               source_files: int, drop: dict[str, Excluded], drop_sizes: dict[str, int],
               table: RuleTable, keep_goldens: bool, apply: bool) -> None:
    print(f"first public commit — mode {mode}")
    print(f"  source              {ref} ({sha[:8]})")
    print(f"  output              {out}")
    print(f"  source commits      {source_commits}")
    print(f"  source tracked      {source_files}")
    print(f"  rule table          {GUARD_PATH} @ {sha[:8]} (blob {table.source_blob[:8]})")
    print(f"  guard rules         {len(table.rules)} live"
          + (" + #2617 arm LIVE" if table.goldens_live
             else " (+ #2617 frames kept)" if keep_goldens else " + #2617 frames dropped"))
    print(f"  history rules       {len(HISTORY_RULES)} path classes")
    print(f"  excluded paths      {len(drop)} distinct ({fmt_mib(sum(drop_sizes.values()))} of blobs)")
    by_reason: dict[str, list[str]] = {}
    for e in drop.values():
        by_reason.setdefault(e.reason, []).append(e.path)
    for reason, paths in sorted(by_reason.items(), key=lambda kv: -len(kv[1])):
        print(f"    {len(paths):5d}  {reason}")
    if mode == "squash":
        print("  history             none by construction — the archive carries no .git")
        print("  commits to write    1")
    else:
        print("  history             rewritten with git-filter-repo --invert-paths")
        print("  commits to write    not measurable without rewriting")
    if not apply:
        print("\ndry run — no directory written. Pass --apply to build and verify.")


def print_result(out: Path, mode: str, source_commits: int,
                 drop: dict[str, Excluded], drop_sizes: dict[str, int],
                 archives: dict[str, tuple[str, str]], findings: list[str],
                 stats: dict[str, object]) -> int:
    head = run(["git", "-C", str(out), "rev-parse", "--short", "HEAD"]).stdout.strip()
    commits = int(run(["git", "-C", str(out), "rev-list", "--count", "HEAD"]).stdout.strip())
    refs = run(["git", "-C", str(out), "for-each-ref", "--format=%(refname)", "refs/"]).stdout.split()
    git_kib = du_kib(out / ".git")
    count = run(["git", "-C", str(out), "count-objects", "-vH"]).stdout.strip().splitlines()
    media_n, media_b = media_totals(out)

    print("\nbuilt")
    print(f"  head                {head}  ({commits} commit{'s' if commits != 1 else ''})")
    print(f"  refs                {', '.join(refs) if refs else '<none>'}")
    print(f"  tracked files       {stats['files']}")
    print(f"  .git on disk        {git_kib} KiB ({git_kib / 1024:.2f} MiB)")
    for line in count:
        if line.startswith(("size-pack:", "in-pack:", "count:", "size:")):
            print(f"  {line}")
    print(f"  blobs       {stats['blobs']:>8}  {fmt_mib(int(stats['blob_bytes']))} of content")
    print(f"  media blobs {media_n:>8}  {fmt_mib(media_b)} (game archive included if any)")

    print("\nverification")
    print(f"  tree paths          {stats['files']} tracked, {stats['tree_refused']} refused")
    print(f"  object graph        {stats['objects']} object(s), {stats['obj_paths']} distinct "
          f"historical path(s), {stats['obj_refused']} refused")
    print(f"  excluded blobs      {stats['excluded_oids']} known from source, "
          f"{stats['shared_oids']} survive, {stats['shared_permitted']} shared with a permitted path")
    print(f"  archive sha256      {len(archives)} archive(s) known, "
          f"{stats['archive_hits']} present among {stats['blobs']} blobs")
    present = stats["archive_present"]
    for digest, (oid, path) in archives.items():
        verdict = "PRESENT" if digest in present else "absent"
        print(f"    sha256 {digest}  {verdict}   ({path}, object {oid[:8]})")
    print(f"  log pathspec        {stats['log']} commit(s) for "
          f"'Balatro V0.11/game.love' 'game_unpacked/*' '*.love' 'assets/originals/atlases/*'")
    print(f"  log game_love       {stats['log_game_love']} commit(s)")

    print("\nsurviving history")
    if mode == "curated":
        print(f"  source commits      {source_commits}")
        print(f"  surviving commits   {commits}")
        print(f"  pruned              {source_commits - commits}")
    else:
        print(f"  source history      {source_commits} commits discarded (the archive has none)")
        print(f"  surviving commits   {commits}")
    print(f"  excluded in source  {len(drop)} path(s), "
          f"{fmt_mib(sum(drop_sizes.values()))} of blobs")
    print("  largest surviving blobs (all history):")
    for size, path in largest_blobs(out):
        print(f"    {fmt_mib(size):>10}  {path}")

    if findings:
        print("\nfindings")
        for f in findings:
            print(f"  ✗ {f}")
        print("\nverdict: findings — this repository is not publishable as it stands.")
        return 1
    print("\nverdict: ok — no excluded path in the tree, no excluded blob in the object graph,")
    print("         the archive's sha256 is absent, and the ticket's log pathspec is empty.")
    return 0


# ── main ─────────────────────────────────────────────────────────────────────

def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(
        description="build and verify a candidate first public commit (#2613)")
    ap.add_argument("--mode", required=True, choices=("squash", "curated"))
    ap.add_argument("--out", required=True, help="directory to write the repository into")
    ap.add_argument("--ref", default="HEAD", help="source ref (default HEAD)")
    ap.add_argument("--apply", action="store_true",
                    help="build and verify; without it the tool is a dry run")
    ap.add_argument("--force", action="store_true", help="replace a non-empty --out")
    ap.add_argument("--keep-goldens", action="store_true",
                    help="keep the 68 tests/integration/golden/ frames. Dropping them is the "
                         "default: #2617 (adopted 2026-12-03, keep the harness and the map, "
                         "drop the frames) decided the frames do not publish. This flag builds "
                         "the private shape, whose local pixel gate needs them")
    ap.add_argument("--drop-goldens", action="store_true", help=argparse.SUPPRESS)
    ap.add_argument("--message", default=DEFAULT_MESSAGE, help="squash commit message")
    args = ap.parse_args(argv)

    if args.drop_goldens and args.keep_goldens:
        print("first-commit: --drop-goldens and --keep-goldens are opposites", file=sys.stderr)
        return 2
    if args.drop_goldens:
        print("first-commit: note: dropping the frames is the default now (#2617, adopted "
              "2026-12-03); --drop-goldens is kept as a no-op for older scripts", file=sys.stderr)
    keep_goldens = args.keep_goldens

    try:
        repo = repo_root()
        sha = resolve(repo, args.ref)
        table = source_rules(repo, sha)
        if not keep_goldens and not (table.deferred or table.goldens_live):
            raise Unauditable(
                "no #2617 goldens arm to source: neither live nor commented in the rule table. "
                "Refusing to invent one")

        out = Path(args.out).expanduser().resolve()
        if out == repo or repo in out.parents:
            raise Unauditable(f"refusing to write inside the source repository: {out}")
        if out.exists() and out.is_file():
            raise Unauditable(f"{out} is a file, not a directory")
        if out.exists() and any(out.iterdir()) and not args.force:
            raise Unauditable(f"{out} is not empty — pass --force to replace it")

        source_commits = int(run(["git", "-C", str(repo), "rev-list", "--count", sha]).stdout.strip())
        source_files = len(tree_paths(repo, sha))
        drop, drop_sizes = collect_excluded(repo, sha, table, keep_goldens)
        archives = archive_hashes(repo, sha)
        excluded_oids = excluded_blob_ids(repo, sha, table, keep_goldens)

        print_plan(args.mode, args.ref, sha, out, source_commits, source_files,
                   drop, drop_sizes, table, keep_goldens, args.apply)
        if not args.apply:
            return 0

        if out.exists():
            shutil.rmtree(out) if out.is_dir() else out.unlink()

        with tempfile.TemporaryDirectory(prefix="first-commit-") as td:
            if args.mode == "squash":
                extract_archive(repo, sha, out)
                remove_paths(out, drop)
                init_repo(out)
                commit_squash(repo, sha, out, args.message)
                run(["git", "-C", str(out), "gc", "--prune=now", "--quiet"], check=False)
                expected: list[str] | None = [p for p in tree_paths(repo, sha) if p not in drop]
            else:
                build_curated(repo, args.ref, sha, out, list(drop), Path(td) / "drop-paths.txt")
                expected = [p for p in tree_paths(repo, sha) if p not in drop]

        findings, stats = verify(out, table, keep_goldens, archives, excluded_oids)
        actual = set(indexed_paths(out))
        if expected is not None:
            want = set(expected)
            missing = sorted(want - actual)
            extra = sorted(actual - want)
            if missing or extra:
                findings.append(
                    f"tip tree differs from the planned tree: {len(missing)} missing, "
                    f"{len(extra)} extra (first: {(missing or extra)[0]})")
                for p in missing[:10]:
                    print(f"  missing: {p}")
                for p in extra[:10]:
                    print(f"  extra:   {p}")
            stats["expected"] = len(want)
            stats["missing"] = len(missing)
            stats["extra"] = len(extra)

        return print_result(out, args.mode, source_commits,
                            drop, drop_sizes, archives, findings, stats)
    except Unauditable as exc:
        print(f"🛑 first-commit: {exc}", file=sys.stderr)
        print("   could-not-audit — nothing was built or published.", file=sys.stderr)
        return 2
    except subprocess.CalledProcessError as exc:
        print(f"🛑 first-commit: command failed: {' '.join(exc.cmd)}", file=sys.stderr)
        if exc.stderr:
            print(exc.stderr.decode() if isinstance(exc.stderr, bytes) else exc.stderr, file=sys.stderr)
        return 2
    except KeyboardInterrupt:
        return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
