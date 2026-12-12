#!/usr/bin/env python3
"""Build PSP textures from assets/manifest.json (Phase 1 asset pipeline).

The single converter for the standardised pipeline:

- role "carray":      PNG -> pre-swizzled 16-bit ABGR4444 C arrays, bit-identical
                      to the pixels the runtime decodes and to the legacy
                      tools/convert_assets.py: all three share
                      tools/texture_quant.py (GH #1326). Swizzle, pow2 padding
                      and C array formatting match convert_assets.py too. Also
                      regenerates tex_manifest.c/h.
- role "runtime_png": already PNG — deployed beside EBOOT and loaded at runtime.
                      Nothing to convert, only validated.

Validation (merged from scripts/check-assets.sh + scripts/check-tex-manifest.sh):
  - size > max_dim            -> hard fail
  - not 8-bit RGB(A)          -> hard fail
  - NPOT                      -> never flagged (pow2 padding handles it)
  - orphan tex_*.c in the target dir not in manifest -> hard fail
  - asset PNG not referenced  -> warning

Generated dir: build/generated/ (the Makefile's TEX_GEN_DIR). The legacy
src/generated/ (tools/convert_assets.py's default) is only a fallback for
--verify/--selfcheck, used when build/generated does not exist.

Usage:
    python3 tools/build_textures.py --verify             # diff vs build/generated/, writes nothing
    python3 tools/build_textures.py --outdir DIR         # full regeneration
    python3 tools/build_textures.py --selfcheck          # round-trip self-check
    python3 tools/build_textures.py --headers-only --outdir DIR
                                                         # declaration headers only (#2623)

Exit codes (--verify/--selfcheck): 0 = pass, 1 = drift/orphan/mismatch,
2 = cannot verify (target dir missing -- reported, never a traceback).
"""

import argparse
import hashlib
import json
import os
import re
import shutil
import sys
import tempfile
from pathlib import Path

# GH #1326: the quantiser is shared with the runtime and with the other baker —
# one implementation (tools/texture_quant.py), pinned to src/quant.c by
# tests/unit/test_quant_parity.c. Never define a local quantiser here.
sys.path.insert(0, str(Path(__file__).resolve().parent))
from texture_quant import rgba_bytes_to_abgr4444_dithered  # noqa: E402

try:
    from PIL import Image
except ImportError:
    print("Error: PIL (Pillow) is required. Install with: pip install Pillow", file=sys.stderr)
    sys.exit(1)

REPO_ROOT = Path(__file__).resolve().parent.parent
MANIFEST_PATH = REPO_ROOT / "assets" / "manifest.json"
# build/generated is where the Makefile generates (TEX_GEN_DIR). The legacy
# src/generated (tools/convert_assets.py's default) is a fallback only.
GEN_DIR = REPO_ROOT / "build" / "generated"
LEGACY_GEN_DIR = REPO_ROOT / "src" / "generated"

MAX_DIM = 512
VALID_MODES = ("RGBA", "RGB", "LA", "L")  # 8-bit sources

MANIFEST_H = """\
// AUTO-GENERATED -- do not edit by hand
#pragma once
#include <stdint.h>

typedef struct {
    const char *name;
    int pw;
    int ph;
    const uint16_t *data;
} CArrayTexture;

extern const CArrayTexture g_carray_textures[];
extern const int g_carray_texture_count;
"""


# ── Conversion: ONE implementation with the runtime (tools/texture_quant.py,
#    GH #1326) — imported above, never re-defined here ─────────────────────

def next_pow2(v: int) -> int:
    return 1 << (v - 1).bit_length()


def swizzle(pixels_16, pw: int, ph: int):
    """Swizzle 16-bit pixels row-major -> PSP GE 8x8 block layout (swizzle_fast)."""
    width_blocks = pw // 8
    height_blocks = ph // 8
    out = [0] * (pw * ph)
    dst = 0
    for blocky in range(height_blocks):
        for blockx in range(width_blocks):
            for j in range(8):
                src = (blocky * 8 + j) * pw + blockx * 8
                out[dst:dst + 8] = pixels_16[src:src + 8]
                dst += 8
    return out


def clean_name(stem: str) -> str:
    return re.sub(r'[^a-zA-Z0-9_]', '_', stem)


# ── Manifest handling ─────────────────────────────────────────────────────

def load_manifest() -> list:
    return json.loads(MANIFEST_PATH.read_text())["textures"]


def baked_entries(entries, include_dev_only: bool = False) -> list:
    """Entries that belong in the bake.

    An entry marked "dev_only": true is a development artefact (tools/
    sprite_loop.py registers its POC sprites that way): it is excluded from the
    release bake -- it cannot cost EBOOT .rodata -- and only comes back with
    --include-dev-only, which is what a dev build passes to render it (GH #1327).
    """
    return [e for e in entries if include_dev_only or not e.get("dev_only")]


def resolve_src(entry):
    """Return (png_path, header_path_string) for a manifest entry.

    The header string is what gets embedded in the generated C file. Committed
    carrays carry the absolute path of the worktree they were generated in
    (e.g. .../PSP-latro-1-worktrees/poles/...); keep it verbatim so regeneration
    stays byte-identical. If that stale path no longer exists on disk, fall back
    to the current repo's file for reading (header keeps the committed string).
    """
    src = entry["src"]
    p = Path(src)
    if p.exists():
        # ponytail: relative srcs keep a relative header — embedding the
        # generator's absolute path made --verify fail on any other machine
        # (the committed absolute worktree paths below stay verbatim).
        return p, src if os.path.isabs(src) else src
    if os.path.isabs(src) and "/assets/" in src:
        rp = REPO_ROOT / src[src.index("/assets/") + 1:]
        if rp.exists():
            return rp, src
    raise FileNotFoundError(f"{entry['name']}: source not found: {src}")


def validate_entry(entry) -> None:
    if "dev_only" in entry and not isinstance(entry["dev_only"], bool):
        print(f"ERROR: {entry['name']}: dev_only must be a boolean", file=sys.stderr)
        sys.exit(1)
    png, _ = resolve_src(entry)
    img0 = Image.open(png)
    w, h = img0.size
    if w > MAX_DIM or h > MAX_DIM:
        print(f"ERROR: {entry['name']}: {png} is {w}x{h}, max is {MAX_DIM}x{MAX_DIM}",
              file=sys.stderr)
        sys.exit(1)
    # #2513: the manifest's authored size must equal the artefact's. The gate has the
    # same check (tools/check_asset_geometry.py); this one keeps the build from baking a
    # record that the gate would then reject, and names both numbers when it disagrees.
    if "w" in entry or "h" in entry:
        if (entry.get("w"), entry.get("h")) != (w, h):
            print(f"ERROR: {entry['name']}: manifest says {entry.get('w')}x{entry.get('h')}, "
                  f"{png} is {w}x{h}", file=sys.stderr)
            sys.exit(1)
    if img0.mode not in VALID_MODES:
        print(f"ERROR: {entry['name']}: {png} has unsupported format {img0.mode} "
              f"(need 8-bit RGB/RGBA)", file=sys.stderr)
        sys.exit(1)


def build_carray(entry):
    """Return (c_text, name, pw, ph) for one carray entry, without touching disk."""
    png, header = resolve_src(entry)
    name = clean_name(png.stem)
    if name != entry["name"]:
        print(f"ERROR: manifest name '{entry['name']}' != derived '{name}'", file=sys.stderr)
        sys.exit(1)

    img = Image.open(png).convert("RGBA")
    w, h = img.size
    # Pad to power-of-2
    pw, ph = next_pow2(w), next_pow2(h)
    if pw != w or ph != h:
        padded = Image.new("RGBA", (pw, ph), (0, 0, 0, 0))
        padded.paste(img, (0, 0))
        img = padded

    # Dithered, with the #1069 already-4444 fast path and the #1641 flat-fill
    # test — the same function the runtime uses, so baked carrays and archive
    # PNGs cannot disagree (#1326). The whole buffer goes through at once so
    # each texel's neighbours are available, exactly as the loader loop in
    # graphics.c and convert_assets.py do; x, y are padded-image coordinates.
    raw = img.tobytes()
    pixels_16 = rgba_bytes_to_abgr4444_dithered(raw, pw, ph)
    swizzled = swizzle(pixels_16, pw, ph)

    count = pw * ph
    lines = [
        f"// AUTO-GENERATED from {header}",
        '#include "tex_manifest.h"',
        "",
        f"const uint16_t tex_{name}_data[{count}] __attribute__((aligned(16))) = {{",
    ]
    hex_vals = [f"0x{v:04X}" for v in swizzled]
    for i in range(0, count, 12):
        chunk = hex_vals[i:i + 12]
        lines.append("    " + ", ".join(chunk) + ",")
    lines.append("};")
    return "\n".join(lines) + "\n", name, pw, ph


def write_geometry(outdir: Path, entries) -> None:
    """Write tex_geometry.h — the authored size of each texture (#2513).

    The manifest carries the size; this puts it where C can read it, so a consumer does
    not re-type a number and the gate has one record to compare the PNG against
    (tools/check_asset_geometry.py). Generated from the same entries the build uses, so
    the header cannot describe a different set of objects than the carrays.
    """
    lines = [
        "// AUTO-GENERATED -- do not edit by hand (#2513)",
        "// Authored pixel size of each texture, from assets/manifest.json.",
        "// Grep a name here instead of typing its size at a call site.",
        "#pragma once",
        "",
    ]
    for e in entries:
        name = clean_name(e["name"]).upper().replace("-", "_").replace(".", "_")
        w, h = e.get("w"), e.get("h")
        if w is None or h is None:
            continue
        lines.append(f"#define TEX_GEOM_{name}_W {int(w)}")
        lines.append(f"#define TEX_GEOM_{name}_H {int(h)}")
    (outdir / "tex_geometry.h").write_text("\n".join(lines) + "\n")


def write_manifest(outdir: Path, textures: list, aliases: list = None,
                   banner: str = None) -> None:
    """Write tex_manifest.h (stable) and tex_manifest.c (regenerated).

    banner, when given, is the second line of tex_manifest.c. Only the
    --headers-only/--only path passes one, so a file that does not describe a
    complete bake says so where a reader (or cmd_verify) will see it.
    """
    (outdir / "tex_manifest.h").write_text(MANIFEST_H)

    c_lines = [
        "// AUTO-GENERATED -- do not edit by hand",
        '#include <stddef.h>',
        '#include "tex_manifest.h"',
        "",
    ]
    if banner:
        c_lines.insert(1, f"// {banner}")
    # Include canonical files first, then aliases (aliases #define to canonical data)
    for name, pw, ph in textures:
        c_lines.append(f'#include "tex_{name}.c"')
    if aliases:
        for name, canonical in aliases:
            c_lines.append(f'#include "tex_{name}.c"')

    c_lines += [
        "",
        "const CArrayTexture g_carray_textures[] = {",
    ]
    for name, pw, ph in textures:
        c_lines.append(f'    {{ "{name}", {pw}, {ph}, tex_{name}_data }},')
    if aliases:
        for name, canonical in aliases:
            # Aliases share the canonical's dimensions — look them up
            pw = ph = 0
            for n, p, h in textures:
                if n == canonical:
                    pw, ph = p, h
                    break
            c_lines.append(f'    {{ "{name}", {pw}, {ph}, tex_{name}_data }},')
    c_lines += [
        "    { NULL, 0, 0, NULL }",
        "};",
        f"const int g_carray_texture_count = {len(textures) + (len(aliases) if aliases else 0)};",
        "",
    ]

    (outdir / "tex_manifest.c").write_text("\n".join(c_lines) + "\n")


def convert_carray(entry, outdir: Path):
    """Generate one tex_*.c into outdir. Returns (name, pw, ph)."""
    text, name, pw, ph = build_carray(entry)
    outdir.mkdir(parents=True, exist_ok=True)
    (outdir / f"tex_{name}.c").write_text(text)
    return name, pw, ph


# ── Validation (merged) ───────────────────────────────────────────────────

def orphan_check(entries, gendir: Path) -> None:
    """Any tex_*.c in gendir not in the manifest is a hard fail (was check-tex-manifest.sh).

    Takes the dir to check, so each caller checks the dir it actually
    generates or verifies. Globbing a module constant instead (the previous
    behaviour) meant the guard scanned a path that does not exist in a build
    tree, so it could never fire -- Makefile's --gendir never reached it.
    """
    names = {f"tex_{e['name']}.c" for e in entries if e["role"] == "carray"}
    if not gendir.is_dir():
        return
    for f in sorted(gendir.glob("tex_*.c")):
        if f.name == "tex_manifest.c":
            continue
        if f.name not in names:
            print(f"ERROR: {f.name} is not in assets/manifest.json (orphan carray)",
                  file=sys.stderr)
            print("  if a manifest entry was just deleted, clear the generated dir: "
                  "rm -rf build/generated (make clean does not touch it)", file=sys.stderr)
            sys.exit(1)


def unreferenced_warns(entries) -> None:
    """Warn about asset PNGs the manifest does not reference (informational)."""
    refs = set()
    for e in entries:
        src = e["src"]
        if os.path.isabs(src):
            if "/assets/" in src:
                refs.add(src[src.index("/assets/") + 1:])
        else:
            refs.add(src)
    for root, dirs, files in os.walk(REPO_ROOT / "assets"):
        # svg/svg-out/specs/recipes are dev inputs, not deployable art. The
        # recipes/ sprite-POC set was the source of the #1327 dead carrays.
        dirs[:] = [d for d in dirs if d not in ("svg", "svg-out", "specs", "recipes", ".git")]
        for fn in sorted(files):
            if not fn.endswith(".png"):
                continue
            rel = os.path.relpath(os.path.join(root, fn), REPO_ROOT)
            if rel.startswith("assets/originals/textures/"):  # archive originals, not filesystem-loaded
                continue
            if fn.startswith(("font_", "rounded_rect", "bg_")):
                continue
            if rel not in refs:
                print(f"WARNING: {rel} not referenced by assets/manifest.json")


# ── Modes ─────────────────────────────────────────────────────────────────

def cannot_verify(gendir: Path) -> int:
    """Report a missing/empty generated dir as exit 2 -- "not checked" must not read as "passed"."""
    print(f"ERROR: no generated carrays at {gendir} -- nothing to verify.", file=sys.stderr)
    print("  generate it:      python3 tools/build_textures.py --outdir build/generated",
          file=sys.stderr)
    print("  or point at one:  --gendir DIR", file=sys.stderr)
    return 2


def resolve_gendir(explicit) -> Path:
    """--gendir wins; otherwise the first existing of build/generated, src/generated."""
    if explicit:
        return Path(explicit)
    for cand in (GEN_DIR, LEGACY_GEN_DIR):
        if cand.is_dir():
            return cand
    return GEN_DIR


def cmd_verify(gendir: Path, include_dev_only: bool = False) -> int:
    # A dir that exists but holds no carrays is not verifiable either: the
    # compare loop would report "all 0 files byte-identical" -- a false pass.
    if not gendir.is_dir() or not any(gendir.glob("tex_*.c")):
        return cannot_verify(gendir)
    manifest_c = gendir / "tex_manifest.c"
    # #2623: a headers-only output describes a partial set by construction. Diffing
    # it against a full regeneration reports drift for a file that was never meant
    # to match, so say "not verifiable" instead of either pass or drift.
    if manifest_c.exists() and PARTIAL_BANNER in manifest_c.read_text():
        print(f"ERROR: {manifest_c} is a headers-only (#2623) bake -- no pixels to verify.",
              file=sys.stderr)
        print("  run the release bake first: python3 tools/build_textures.py --outdir build/generated",
              file=sys.stderr)
        return 2
    entries = load_manifest()
    for e in entries:
        validate_entry(e)
    orphan_check(entries, gendir)
    unreferenced_warns(entries)

    baked = baked_entries(entries, include_dev_only)
    carrays = [e for e in baked if e["role"] == "carray"]
    committed = [e for e in carrays if (gendir / f"tex_{e['name']}.c").exists()]
    new = [e for e in carrays if e not in committed]
    dev_present = [e["name"] for e in entries if e.get("dev_only")
                   and (gendir / f"tex_{e['name']}.c").exists()]

    tmp = Path(tempfile.mkdtemp(prefix="build_textures_verify_"))
    keep_tmp = False
    try:
        # Regenerate through generate_into() -- the same call --outdir uses.
        # Anything else means verify compares its own idea of the output against
        # build's: a dedupe added to build alone made verify report every alias
        # stub as drift, unconditionally (GH #1349).
        results, aliases = generate_into(tmp, baked)

        # Compare only the files this bake produces. Globbing the dir made any
        # unrelated tex_*.c in it read as DRIFT; an undeclared carray is what
        # orphan_check() rejects (GH #1327).
        expected = [f"tex_{e['name']}.c" for e in carrays]
        expected += ["tex_manifest.c", "tex_manifest.h"]
        to_compare = sorted(n for n in expected if (gendir / n).exists())
        diffs = [n for n in to_compare
                 if (gendir / n).read_bytes() != (tmp / n).read_bytes()]
        if diffs:
            keep_tmp = True
            print(f"DRIFT DETECTED: {len(diffs)} file(s) differ from regenerated output:",
                  file=sys.stderr)
            for n in diffs:
                print(f"  - {n}", file=sys.stderr)
            print(f"  (inspect: {tmp})", file=sys.stderr)
            return 1
        print(f"BYTE-IDENTICAL: all {len(to_compare)} files in {gendir} "
              f"({len(results)} carrays + {len(aliases)} aliases + tex_manifest.c/h) "
              f"match regenerated output.")
        if new:
            print(f"NOTE: {len(new)} manifest carrays not yet committed: "
                  f"{', '.join(e['name'] for e in new)} (expected Phase 1 additions).")
        if dev_present and not include_dev_only:
            print(f"NOTE: {len(dev_present)} dev_only carray(s) present, excluded from the "
                  f"release bake: {', '.join(dev_present)}")
        return 0
    finally:
        # A drift report tells the reader to inspect this dir, so a failure has to
        # leave it behind -- deleting it on the way out made that line a lie.
        if not keep_tmp:
            shutil.rmtree(tmp, ignore_errors=True)


def cmd_selfcheck(gendir: Path, include_dev_only: bool = False) -> int:
    if not gendir.is_dir() or not any(gendir.glob("tex_*.c")):
        return cannot_verify(gendir)
    entries = load_manifest()
    carrays = [e for e in baked_entries(entries, include_dev_only) if e["role"] == "carray"]

    # Round-trip the largest committed carray: regenerated text must be byte-identical.
    entry = carrays[0]  # Jokers_0_0 (512x512)
    text, name, pw, ph = build_carray(entry)
    committed = gendir / f"tex_{name}.c"
    assert committed.exists(), f"committed {committed} missing"
    assert text == committed.read_text(), f"regenerated tex_{name}.c differs from committed"

    m = re.search(r"_data\[(\d+)\]", text)
    assert m, "array size declaration missing"
    assert int(m.group(1)) == pw * ph, "declared array size != pw*ph"

    body = text.split("{", 1)[1].rsplit("}", 1)[0]
    toks = [t.strip() for t in re.split(r"[,\s]+", body) if t.strip()]
    assert len(toks) == pw * ph, f"expected {pw*ph} hex values, got {len(toks)}"
    assert all(re.fullmatch(r"0x[0-9A-F]{4}", t) for t in toks), "malformed hex token"

    # First swizzled pixel equals first pixel of the padded source (block 0,0).
    png, _ = resolve_src(entry)
    img0 = Image.open(png)
    padded = img0.convert("RGBA")
    pw2, ph2 = next_pow2(img0.size[0]), next_pow2(img0.size[1])
    if (pw2, ph2) != img0.size:
        padded = Image.new("RGBA", (pw2, ph2), (0, 0, 0, 0))
        padded.paste(img0.convert("RGBA"), (0, 0))
    first = rgba_bytes_to_abgr4444_dithered(padded.tobytes(), pw2, ph2)[0]
    assert int(toks[0], 16) == first, "first pixel round-trip failed"

    # Manifest internal consistency: includes == entries == count.
    mtext = (gendir / "tex_manifest.c").read_text()
    includes = re.findall(r'#include "tex_\w+\.c"', mtext)
    n_entries = len(re.findall(r'^\s+\{ "[^"]+", \d+, \d+, tex_\w+_data \},$', mtext, re.M))
    m_count = re.search(r"g_carray_texture_count = (\d+);", mtext)
    assert m_count, "g_carray_texture_count missing"
    n_count = int(m_count.group(1))
    assert len(includes) == n_entries == n_count, "manifest includes/entries/count disagree"

    print(f"SELFCHECK PASS: tex_{name}.c byte-identical, {len(toks)} pixels, "
          f"manifest consistent ({n_count} entries)")
    return 0


ALIAS_TEMPLATE = ("// AUTO-GENERATED alias (identical to %s)\n"
                  "#include \"tex_manifest.h\"\n"
                  "#define tex_%s_data tex_%s_data\n")

# #2623: written into tex_manifest.c by --headers-only. A description of a partial
# bake must not be mistakable for the full one, so cmd_verify refuses it as
# "cannot verify" (exit 2) instead of diffing headers it did not regenerate in full.
PARTIAL_BANNER = ("PARTIAL BAKE (#2623 --headers-only): declarations only, no release pixels.")


def generate_into(outdir: Path, entries, log=None):
    """Write the carrays (identical PNGs deduped to #define aliases) + manifest into outdir.

    The single generation path: --outdir/--build and --verify's regeneration both
    come through here, so the two cannot disagree about what the output is. Returns
    (results, aliases), the same pair write_manifest() records.
    """
    carrays = [e for e in entries if e["role"] == "carray"]
    outdir.mkdir(parents=True, exist_ok=True)
    results = []
    aliases = []  # (name, canonical) for deduped entries
    seen_hashes = {}  # sha256 -> canonical name
    for e in carrays:
        png_path = REPO_ROOT / e["src"]
        src_hash = hashlib.sha256(png_path.read_bytes()).hexdigest()
        tex_path = outdir / ("tex_%s.c" % e["name"])
        if src_hash in seen_hashes:
            canonical = seen_hashes[src_hash]
            tex_path.write_text(ALIAS_TEMPLATE % (canonical, e["name"], canonical))
            aliases.append((e["name"], canonical))
            if log:
                log("  -> %s (alias of %s)" % (tex_path, canonical))
        else:
            seen_hashes[src_hash] = e["name"]
            results.append(convert_carray(e, outdir))
            if log:
                log("  -> %s" % tex_path)
    write_manifest(outdir, results, aliases)
    write_geometry(outdir, entries)
    return results, aliases


def cmd_build(outdir: Path, include_dev_only: bool = False) -> int:
    entries = load_manifest()
    for e in entries:
        validate_entry(e)
    orphan_check(entries, outdir)
    unreferenced_warns(entries)

    baked = baked_entries(entries, include_dev_only)
    skipped = [e["name"] for e in entries if e.get("dev_only") and not include_dev_only]
    results, aliases = generate_into(outdir, baked, log=print)
    print("  -> %s" % (outdir / "tex_manifest.c"))
    print("  -> %s" % (outdir / "tex_manifest.h"))
    print("Done. %d carrays + %d aliases." % (len(results), len(aliases)))
    if skipped:
        print(f"  ({len(skipped)} dev_only carray(s) excluded from this bake: "
              f"{', '.join(skipped)}; pass --include-dev-only for a dev build)")
    return 0


def cmd_headers_only(outdir: Path, include_dev_only: bool = False, only=()) -> int:
    """Write the declaration headers without opening a single PNG (#2623).

    The host suite needs tex_geometry.h (dimensions) for the nine suites that link
    src/ui/sidebar.c, and test_sidebar_bake includes one carray whose source is ours.
    No host link set reads a game-derived pixel: the four #2087 link sets reached
    tex_manifest.h through two includes that used no symbol from it, and the only
    reader of g_carray_textures (src/graphics.c:726) is not compiled by any host
    target. So a manifest-only pass is the whole host requirement, and it keeps
    working on a tree whose 20 derived files are absent.

    --only NAME (repeatable) also bakes those entries, which is how the Makefile
    produces tex_sidebar_bg.c from assets we ship. Omitted entries are not even
    validated, so a missing game-derived source is neither read nor reported here:
    the release bake (--outdir) stays the only path that can fail on absent art.

    The output is marked PARTIAL_BANNER and must go to its own directory, NOT
    build/generated: the root Makefile treats build/generated/tex_manifest.c as the
    full bake's target, and a partial file there would look up to date and be
    linked into the EBOOT with most textures missing.
    """
    entries = load_manifest()
    by_name = {e["name"]: e for e in entries}

    selected = []
    for name in only:
        entry = by_name.get(name)
        if entry is None:
            print(f"ERROR: --only {name}: no entry with that name in assets/manifest.json",
                  file=sys.stderr)
            return 1
        if entry["role"] != "carray":
            print(f"ERROR: --only {name}: role is {entry['role']}, not carray", file=sys.stderr)
            return 1
        selected.append(entry)

    outdir.mkdir(parents=True, exist_ok=True)
    results = []
    for entry in selected:
        try:
            validate_entry(entry)
            results.append(convert_carray(entry, outdir))
        except FileNotFoundError as exc:
            print(f"ERROR: {exc}", file=sys.stderr)
            return 1

    carrays = len([e for e in baked_entries(entries, include_dev_only)
                   if e["role"] == "carray"])
    write_manifest(outdir, results, [], banner=PARTIAL_BANNER)
    write_geometry(outdir, entries)
    print(f"Headers-only: {len(results)} of {carrays} carrays baked, "
          f"tex_manifest.h + tex_geometry.h written from assets/manifest.json.")
    print(f"  -> {outdir / 'tex_manifest.h'}")
    print(f"  -> {outdir / 'tex_geometry.h'}")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Build PSP textures from assets/manifest.json (Phase 1 asset pipeline)")
    parser.add_argument("--outdir", default=None,
                        help="Write generated carrays + manifest to DIR (default: build/generated/)")
    parser.add_argument("--gendir", default=None,
                        help="Generated-file dir for --verify/--selfcheck comparison "
                             "(default: build/generated/, or src/generated/ if that exists)")
    parser.add_argument("--verify", action="store_true",
                        help="Regenerate into a temp dir and diff against the generated dir "
                             "(writes nothing; exit 0 iff byte-identical)")
    parser.add_argument("--selfcheck", action="store_true",
                        help="Run a round-trip self-check and exit")
    parser.add_argument("--include-dev-only", action="store_true",
                        help='Also bake entries marked "dev_only": true (dev builds only; '
                             "they are excluded from the release bake)")
    parser.add_argument("--headers-only", action="store_true",
                        help="Write tex_manifest.h + tex_geometry.h from assets/manifest.json "
                             "without opening a PNG (host tests; #2623). Output is marked partial "
                             "and must not be written into build/generated.")
    parser.add_argument("--only", action="append", default=[], metavar="NAME",
                        help="With --headers-only: also bake this manifest entry (repeatable). "
                             "Only the named entries are read or validated.")
    parser.add_argument("--list-src", action="store_true",
                        help="Print the source PNG paths this build reads, one per line, "
                             "relative to the repository root (writes nothing)")
    args = parser.parse_args()

    # #2141: the Makefile's manifest rule used to end its prerequisite list with
    # `$(shell find assets -name '*.png')`. A file that does not exist cannot
    # appear in a find result, so deleting a manifest source made the target
    # look UP TO DATE instead of triggering a regen -- the deleted texture's
    # stale carray stayed in build/generated/ and stayed linked, and the build
    # SUCCEEDED. Asking the generator for the list instead keeps it true when a
    # source is deleted: the path is still declared, still missing, and a
    # missing prerequisite makes the rule fire -- which is what surfaces the
    # FileNotFoundError resolve_src already raises.
    #
    # This is the #1428 fix applied to SOURCES. --list-outputs did the same for
    # the 20 generator outputs and the reasoning is recorded in the Makefile at
    # the UI_GEN_OUT rule; this was the remaining half.
    if args.list_src:
        for entry in baked_entries(load_manifest(), args.include_dev_only):
            try:
                _, rel = resolve_src(entry)
            except FileNotFoundError:
                # Print the path ANYWAY. That is the whole point: a declared
                # source with no file on disk is exactly the state that must
                # regenerate, and a list that silently dropped it would restore
                # the silent-stale bug this flag exists to end.
                rel = entry["src"]
                if os.path.isabs(rel) and "/assets/" in rel:
                    rel = rel[rel.index("/assets/") + 1:]
            print(rel)
        return 0

    gendir = resolve_gendir(args.gendir)
    if args.selfcheck:
        return cmd_selfcheck(gendir, args.include_dev_only)
    if args.verify:
        return cmd_verify(gendir, args.include_dev_only)
    if args.only and not args.headers_only:
        parser.error("--only is only supported with --headers-only")
    outdir = Path(args.outdir) if args.outdir else GEN_DIR
    if args.headers_only:
        return cmd_headers_only(outdir, args.include_dev_only, args.only)
    return cmd_build(outdir, args.include_dev_only)


if __name__ == "__main__":
    sys.exit(main())
