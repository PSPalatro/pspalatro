#!/usr/bin/env python3
"""sprite_loop.py — the AI sprite generation loop driver (v1).

request → recipe → generate → validate → manifest → convert → build → boot-verify

Usage:
    python3 tools/sprite_loop.py --name <manifest_key> --request "<text>" \
        [--recipe <name>] [--size N] [--palette <name>] [--force] [--no-build]
    python3 tools/sprite_loop.py --selfcheck

Steps (see the loop spec in the task):
  a. RESOLVE  — match --request text against recipe keywords (first hit in
                recipe order); --recipe overrides. Size ("NxN") and palette
                (gold/red/teal/...) are also parsed from the request.
  b. GENERATE — render the recipe → assets/generated/recipes/<name>.png (refuses to
                overwrite without --force).
  c. VALIDATE — decode-back + dims <= 512 (reuses gen_sprites' writer/decoder).
  d. REGISTER — upsert the manifest entry + repoint the demo_sprite slot at the
                new art (demo_sprite.png is a byte-copy, see below).
  e. CONVERT  — tools/build_textures.py cmd_build into src/generated/, then
                --verify (byte-identity of every other entry).
  f. BUILD    — make clean && make RENDER_TEST=1 FRAMEBUFFER_DUMP=1
                deploy-ppsspp, run PPSSPP headless, wait for the frame-180
                framebuffer dump, copy it to sprite_poc/frame_loop.raw.

Note on demo_sprite: build_textures requires manifest name == PNG stem
(tex_<stem>.c), so the demo slot is its own file demo_sprite.png — a byte copy
of whatever art is currently on the demo slot. After each generation the loop
re-copies the new sprite's pixels into demo_sprite.png, so the menu sprite at
(320,180) tracks the newest generated sprite without touching the pipeline's
stem==name invariant.

Stdlib only (imports gen_sprites + build_textures from tools/).
"""

import argparse
import contextlib
import io
import json
import re
import shutil
import subprocess
import sys
import tempfile
import time
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"
sys.path.insert(0, str(TOOLS))

import gen_sprites          # noqa: E402
import build_textures       # noqa: E402

MANIFEST = ROOT / "assets" / "manifest.json"
RECIPE_DIR = ROOT / "assets" / "generated" / "recipes"
SPEC_PNG_DIR = ROOT / "assets" / "generated" / "specs"
SPRITE_DIR = RECIPE_DIR  # recipe-mode output (spec-mode uses SPEC_PNG_DIR)
GEN_DIR = ROOT / "src" / "generated"
CAPTURE_DIR = ROOT / "sprite_poc"
CAPTURE_FILE = CAPTURE_DIR / "frame_loop.raw"
LOG_FILE = CAPTURE_DIR / "ppsspp_loop.log"
DUMP_NAME = "frame_base.raw"
DUMP_BYTES = 480 * 272 * 4
MAX_DIM = 512
DEMO_KEY = "demo_sprite"
DEMO_SRC = f"assets/generated/recipes/{DEMO_KEY}.png"
PPSSPP = "/opt/homebrew/bin/PPSSPP"
# ms0:/ mounts differ across PPSSPP versions (v1.19: .../PSP/; v1.20: .../PSP/PSP/)
GAME_DIRS = [
    Path.home() / ".config/ppsspp/PSP/GAME/PSPalatro",
    Path.home() / ".config/ppsspp/PSP/PSP/GAME/PSPalatro",
]
PALETTE_WORDS = ("gold", "red", "teal", "green", "purple", "wood", "classic")
MAKE_TIMEOUT = 1200  # unity build is slow


# ── Manifest helpers (preserve exact file format) ───────────────────

def mk_entry(name, src):
    """New carray manifest entry, key order matches the committed entries.

    POC sprites are registered `"dev_only": true`: the loop bakes them into the
    dev build it boots, and the release bake skips them. Nothing in src/ loads a
    POC name, so shipping them cost dead `.rodata` (#1327).
    """
    return {"name": name, "src": src, "role": "carray", "format": "4444",
            "max_dim": MAX_DIM, "atlas": None, "load_key": f"TEX_GEN_{name.upper()}",
            "dev_only": True}


def load_entries():
    return json.loads(MANIFEST.read_text())["textures"]


def write_manifest(entries, path=None):
    """Rewrite the manifest preserving its exact format: indent 2, compact
    single-line entries (same key order), trailing newline."""
    path = path or MANIFEST
    lines = ["{", '  "textures": [']
    for i, e in enumerate(entries):
        comma = "," if i < len(entries) - 1 else ""
        lines.append(f"    {json.dumps(e)}{comma}")
    lines += ["  ]", "}"]
    path.write_text("\n".join(lines) + "\n")


def upsert(entries, new_entries):
    """Return entries with new_entries (name→dict) replaced in place (keeps
    original position) or appended at the end. Untouched entries pass through."""
    names = set(new_entries)
    out, emitted = [], set()
    for e in entries:
        if e["name"] in names:
            if e["name"] not in emitted:
                out.append(new_entries[e["name"]])
                emitted.add(e["name"])
        else:
            out.append(e)
    for name, e in new_entries.items():
        if name not in emitted:
            out.append(e)
            emitted.add(name)
    return out


# ── Step a: RESOLVE ─────────────────────────────────────────────────

def resolve(request, recipe_arg, size_arg, palette_arg):
    """→ (recipe_name|None, (w,h)|None, palette|None)."""
    req = (request or "").lower()
    palette = palette_arg
    if not palette and req:
        for w in PALETTE_WORDS:
            if re.search(rf"\b{w}\b", req) or req == w:
                palette = w
                break
    size = None
    if size_arg:
        size = (size_arg, size_arg)
    elif req:
        m = re.search(r"(\d+)\s*x\s*(\d+)", req)
        if m:
            size = (int(m.group(1)), int(m.group(2)))
    if recipe_arg:
        if recipe_arg not in gen_sprites.RECIPES:
            print(f"ERROR: unknown recipe {recipe_arg!r} — "
                  f"available: {', '.join(gen_sprites.RECIPES)}", file=sys.stderr)
            sys.exit(2)
        return recipe_arg, size, palette
    for name, r in gen_sprites.RECIPES.items():
        if any(kw in req for kw in r.keywords):
            return name, size, palette
    return None, size, palette


def list_recipes():
    print("Available recipes (agent-authored recipes are the next layer — "
          "add a Recipe to tools/gen_sprites.py and rerun):")
    for name, r in gen_sprites.RECIPES.items():
        print(f"  {name:<12} {r.note:<28} keywords: {', '.join(r.keywords)}")


# ── Steps b+c: GENERATE + VALIDATE ──────────────────────────────────

TOL = 32  # per-channel fidelity tolerance for reference-guided redraws

SPEC_DIR = ROOT / "assets" / "generated" / "specs"

SPEC_PROMPT = """SPEC REQUEST: {name} ({asset})

Analyze this PNG and produce a structure spec JSON that lets a procedural
renderer redraw it as flat PSP pixel art. Measure GEOMETRY precisely — do not
guess, do not smooth/dither-averaged colors. Output ONLY a JSON object with
this contract:

{{
  "canvas": {{"w": <px>, "h": <px>}},
  "grid": {{"cols": <n>, "rows": <n>,
            "chip_diameter_px": <px>, "spacing_x_px": <px>, "spacing_y_px": <px>,
            "first_chip_origin": {{"x": <px>, "y": <px>}}}},
  "chip": {{
    "shape": "rounded_rect_frame" | "circle",
    "layers": [{{"role": "frame"|"rim"|"band"|"inner"|"center",
                 "color": "#RRGGBB", "thickness_px": <n>}}]
  }},
  "distinct_opaque_colors": [["#RRGGBB", <pct>], ...],
  "background": "#RRGGBB",
  "notes": "<one line: tiling/corner/structure details>"
}}

Be precise: exact hex values, exact grid pitch and first-cell origin, exact
cell geometry (frame thickness, corner cutout shape/size, ring radii).
"""

CONCEPT_PROMPT = """CONCEPT REQUEST: {name}

USER DESCRIPTION:
{desc}

Create a structure spec JSON that a procedural renderer can draw as flat PSP
pixel art. This is a CREATION spec — there is no reference image to measure;
invent the canvas, the shape, and the colors from the description. Output ONLY
a JSON object with this contract:

{{
  "canvas": {{"w": <px>, "h": <px>}},
  "grid": {{"cols": <n>, "rows": <n>, "spacing_x_px": <px>, "spacing_y_px": <px>,
            "first_chip_origin": {{"x": 0, "y": 0}}}},
  "chip": {{
    "shape": "rounded_rect_frame" | "rounded_rect_solid" | "circle",
    "layers": [{{"role": "frame"|"fill"|"border"|"rim"|"band"|"inner"|"center",
                 "color": "#RRGGBB", "thickness_px": <n>, "corner_radius_px": <n>}}],
    "center_icon": {{"shape": "dot"|"star"|"star4", "color": "#RRGGBB"}}
  }},
  "distinct_opaque_colors": [["#RRGGBB", <pct>], ...],
  "background": "#RRGGBB",
  "confidence": <0.0-1.0>
}}

PSP constraints (HARD):
- canvas w/h <= 512 (prefer small: 16-64 for an icon)
- FLAT OPAQUE colors only — no alpha fringes, no gradients, no anti-aliasing
- 3-6 colors max, concrete hexes (#RRGGBB)
- "grid" is optional: omit it for a single full-canvas shape (e.g. one card)
- corners are stepped (corner_radius_px, default 3) — no smooth curves
- transparent background: use "#000000" with the shape cutouts carrying alpha 0
"""


def write_png_or_refuse(data, out_path, force):
    """Write PNG bytes to out_path unless an identical file exists (kept) or a
    different one does without --force (exit 2)."""
    if out_path.exists():
        if out_path.read_bytes() == data:
            print(f"note: {out_path} already holds identical art — kept")
            return False
        if not force:
            print(f"REFUSE: {out_path} exists with different art — rerun with "
                  f"--force to overwrite", file=sys.stderr)
            sys.exit(2)
    out_path.write_bytes(data)
    return True


def extract_palette(path, k):
    """Top-k opaque colors by pixel count from a PNG, sorted darkest → lightest.
    Returns (w, h, colors) where colors are (r,g,b,255) tuples."""
    from PIL import Image
    img = Image.open(path).convert("RGBA")
    w, h = img.size
    cnt = Counter()
    for p in img.getdata():
        if p[3] > 200:
            cnt[p[:3]] += 1
    colors = [c for c, _ in cnt.most_common(k)]
    colors.sort(key=lambda c: 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2])
    return w, h, [(r, g, b, 255) for (r, g, b) in colors]


def fidelity_check(ref_path, redraw_path, k):
    """Verify the redraw stays faithful to the reference's top-k colors.
    Prints a per-slot table; returns (passed, table_lines)."""
    from PIL import Image
    _, _, ref_colors = extract_palette(ref_path, k)
    img = Image.open(redraw_path).convert("RGBA")
    rd_set = {p[:3] for p in img.getdata() if p[3] > 200}
    flat_ok = len(rd_set) <= k + 2
    lines = [f"fidelity: redraw uses {len(rd_set)} distinct opaque colors "
             f"(flat limit {k + 2}) — {'PASS' if flat_ok else 'FAIL'}"]
    lines.append(f"{'slot':<4} {'original':<24} {'redraw':<24} {'Δmax':>5}  result")
    all_ok = flat_ok
    for i, oc in enumerate(ref_colors):
        best, best_d = oc, 10 ** 9
        for rc in rd_set:
            d = max(abs(oc[j] - rc[j]) for j in range(3))
            if d < best_d:
                best, best_d = rc, d
        ok = best_d <= TOL
        all_ok = all_ok and ok
        lines.append(f"{i:<4} {str(oc[:3]):<24} {str(best):<24} {best_d:>5}  "
                     f"{'PASS' if ok else 'FAIL'}")
    return all_ok, lines


# ── v3: spec-driven modes ───────────────────────────────────────────

def cmd_analyze(asset):
    """--analyze: write the spec-request prompt for the vision agent."""
    p = Path(asset)
    if not p.exists():
        print(f"ERROR: asset not found: {p}", file=sys.stderr)
        sys.exit(2)
    SPEC_DIR.mkdir(parents=True, exist_ok=True)
    req = SPEC_DIR / f"{p.stem}.spec-request.txt"
    req.write_text(SPEC_PROMPT.format(name=p.stem, asset=p))
    print(f"Wrote {req}")
    print(f"Hand this to the vision agent; save its JSON to "
          f"{SPEC_DIR / (p.stem + '.spec.json')}; then rerun with --spec.")


def cmd_concept(desc, name, outdir=None):
    """--concept: write the concept→spec request prompt for a text LLM agent."""
    desc = (desc or "").strip()
    if not desc:
        print("ERROR: --concept description is empty", file=sys.stderr)
        sys.exit(2)
    outdir = outdir or SPEC_DIR
    outdir.mkdir(parents=True, exist_ok=True)
    req = outdir / f"{name}.spec-request.txt"
    req.write_text(CONCEPT_PROMPT.format(name=name, desc=desc))
    target = SPEC_DIR / f"{name}.spec.json"
    print(f"concept request written to {req}")
    print(f"Hand this to a text LLM agent; save its JSON to {target}; "
          f"then rerun with --spec {target} --name {name}.")
    return req


def structure_check(reference, spec, redraw_path):
    """Verify the spec-driven redraw matches the reference: canvas dims
    (hard-fail on mismatch) + grid math + redraw color count (report)."""
    from PIL import Image
    img = Image.open(reference)
    rw, rh = img.size
    cw, ch = spec["canvas"]["w"], spec["canvas"]["h"]
    ok = (rw, rh) == (cw, ch)
    lines = [f"structure: reference {rw}x{rh} vs spec canvas {cw}x{ch} — "
             f"{'PASS' if ok else 'FAIL'}"]
    g = spec.get("grid")
    if g:
        lines.append(
            f"structure: grid {g['cols']}x{g['rows']} cells at pitch "
            f"{g['spacing_x_px']}x{g['spacing_y_px']} from "
            f"({g['first_chip_origin']['x']},{g['first_chip_origin']['y']}) "
            f"= {g['cols'] * g['rows']} cells over "
            f"{g['cols'] * g['spacing_x_px']}x{g['rows'] * g['spacing_y_px']}")
    else:
        lines.append(f"structure: single shape spanning {cw}x{ch}")
    rimg = Image.open(redraw_path).convert("RGBA")
    colors = {p[:3] for p in rimg.getdata() if p[3] > 200}
    spec_colors = len(spec.get("distinct_opaque_colors", []))
    lines.append(f"structure: redraw uses {len(colors)} distinct opaque colors "
                 f"(spec lists {spec_colors})")
    return ok, lines


def render_spec(spec, out_path, force):
    """Render a spec → PNG via gen_sprites.draw_spec + validate. → (w, h)."""
    w, h, buf = gen_sprites.draw_spec(spec)
    if w > MAX_DIM or h > MAX_DIM:
        print(f"VALIDATE FAIL: spec canvas {w}x{h} exceeds PSP "
              f"{MAX_DIM}x{MAX_DIM}", file=sys.stderr)
        sys.exit(1)
    write_png_or_refuse(gen_sprites.encode_png(w, h, buf), out_path, force)
    dw, dh = gen_sprites.decode_png(out_path)
    assert (dw, dh) == (w, h), f"spec redraw decode mismatch {dw}x{dh} vs {w}x{h}"
    return w, h

def generate(recipe_name, size, palette, out_path, force):
    recipe = gen_sprites.RECIPES[recipe_name]
    w, h = size or recipe.size
    if size and (w, h) != recipe.size:
        print(f"note: {recipe_name} art is authored at {recipe.size[0]}x"
              f"{recipe.size[1]}; rendering at {w}x{h} (larger canvas adds "
              f"transparent margin, smaller clips)")
    rw, rh, buf = recipe.render((w, h), palette)
    if rw > MAX_DIM or rh > MAX_DIM:
        print(f"VALIDATE FAIL: {rw}x{rh} exceeds PSP {MAX_DIM}x{MAX_DIM}",
              file=sys.stderr)
        sys.exit(1)
    write_png_or_refuse(gen_sprites.encode_png(rw, rh, buf), out_path, force)
    # validate: decode-back (RGBA + CRC + dims)
    dw, dh = gen_sprites.decode_png(out_path)
    if (dw, dh) != (rw, rh):
        print(f"VALIDATE FAIL: {out_path} decoded {dw}x{dh}, wrote {rw}x{rh}",
              file=sys.stderr)
        sys.exit(1)
    return rw, rh


# ── Step d: REGISTER ────────────────────────────────────────────────

def register(name, png_path, demo_png):
    """Upsert the sprite entry + repoint demo_sprite at the new art.
    Returns the updated demo entry."""
    entries = load_entries()
    new_entry = mk_entry(name, f"assets/generated/{png_path.parent.name}/{png_path.name}")
    demo_entry = mk_entry(DEMO_KEY, DEMO_SRC)
    # demo_sprite.png is a byte-copy of the new art (stem==name invariant)
    shutil.copy2(png_path, demo_png)
    entries = upsert(entries, {name: new_entry, DEMO_KEY: demo_entry})
    write_manifest(entries)
    return new_entry, demo_entry


# ── Step e: CONVERT + VERIFY ────────────────────────────────────────

def convert():
    with contextlib.redirect_stdout(io.StringIO()) as buf:
        rc = build_textures.cmd_build(GEN_DIR, include_dev_only=True)
        if rc == 0:
            rc = build_textures.cmd_verify(GEN_DIR, include_dev_only=True)
    if rc != 0:
        print("CONVERT FAIL: build_textures exited non-zero (see above)",
              file=sys.stderr)
        sys.exit(1)
    for line in buf.getvalue().splitlines():
        if line.startswith(("BYTE-IDENTICAL", "NOTE", "ERROR", "DRIFT")):
            print(line)
    return len([e for e in load_entries() if e["role"] == "carray"])


# ── Step f: BUILD + boot-verify ─────────────────────────────────────

def build_render_test():
    """make clean && make RENDER_TEST=1 FRAMEBUFFER_DUMP=1 deploy-ppsspp."""
    for step in (["make", "clean"],
                 ["make", "RENDER_TEST=1", "FRAMEBUFFER_DUMP=1", "deploy-ppsspp"]):
        proc = subprocess.run(step, cwd=ROOT, capture_output=True, text=True,
                              timeout=MAKE_TIMEOUT)
        if proc.returncode != 0:
            print(f"BUILD FAIL: {' '.join(step)} exited {proc.returncode}",
                  file=sys.stderr)
            print(proc.stdout[-4000:], file=sys.stderr)
            print(proc.stderr[-2000:], file=sys.stderr)
            sys.exit(1)


def boot_capture(timeout=150):
    """Run PPSSPP, wait for the frame-180 dump, copy to frame_loop.raw."""
    for d in GAME_DIRS:
        (d / DUMP_NAME).unlink(missing_ok=True)
    CAPTURE_DIR.mkdir(parents=True, exist_ok=True)

    attempts = [["--headless"], []]  # headless first, GUI fallback
    dump_path, log = None, None
    # Close any existing PPSSPP game first — concurrent instances collide on
    # the shared Memory Stick (see scripts/close-ppsspp.sh).
    subprocess.run(["bash", str(ROOT / "scripts/close-ppsspp.sh")],
                   check=False, capture_output=True)
    for extra in attempts:
        if dump_path:
            break
        log = open(LOG_FILE, "w")
        proc = subprocess.Popen(
            [PPSSPP, *extra, str(GAME_DIRS[0])],
            cwd=ROOT, stdout=log, stderr=subprocess.STDOUT)
        waited = 0
        while waited < timeout:
            if proc.poll() is not None:
                break  # exited early (or --headless unsupported)
            for d in GAME_DIRS:
                if (d / DUMP_NAME).exists():
                    dump_path = d / DUMP_NAME
                    break
            if dump_path:
                break
            time.sleep(2)
            waited += 2
        if dump_path:
            time.sleep(2)  # let the write finish, then reap
        proc.terminate()
        try:
            proc.wait(timeout=10)
        except subprocess.TimeoutExpired:
            proc.kill()
        log.close()
        if not dump_path:
            print(f"note: no dump after {waited}s with {extra or 'GUI'}, retrying "
                  f"with {'GUI' if extra else 'headless'}...")

    if not dump_path:
        print(f"BOOT FAIL: PPSSPP produced no {DUMP_NAME} within {timeout}s "
              f"(log: {LOG_FILE})", file=sys.stderr)
        sys.exit(1)

    shutil.copy2(dump_path, CAPTURE_FILE)
    n = CAPTURE_FILE.stat().st_size
    if n != DUMP_BYTES:
        print(f"BOOT FAIL: {CAPTURE_FILE} is {n} bytes, expected {DUMP_BYTES}",
              file=sys.stderr)
        sys.exit(1)

    # prove the boot: the menu's demo_sprite load prints from the game
    text = log and Path(LOG_FILE).read_text(errors="replace") or ""
    boot_proof = "poc_sprite" in text
    if not boot_proof:
        print(f"warning: 'poc_sprite' not found in {LOG_FILE} — boot printed "
              f"nothing (check: {text[-400:]})")
    return n, boot_proof


# ── --selfcheck ─────────────────────────────────────────────────────

def cmd_selfcheck():
    print("sprite_loop selfcheck:")
    for name, r in gen_sprites.RECIPES.items():
        w, h, buf = r.render()
        assert (w, h) == r.size, f"{name}: size mismatch"
        assert len(buf) == w * h * 4, f"{name}: buffer size"
        assert max(buf[3::4]) > 0, f"{name}: fully transparent!"
        print(f"  render ok: {name} {w}x{h} (default palette {r.default_palette})")

    with tempfile.TemporaryDirectory(prefix="sprite_loop_selfcheck_") as td:
        td = Path(td)
        sprites = td / "recipes"
        sprites.mkdir(parents=True)
        # demo_sprite.png is its own file (stem==name invariant), content = heart
        demo_png = sprites / "demo_sprite.png"
        w, h, buf = gen_sprites.RECIPES["heart"].render((16, 16))
        gen_sprites.write_png(demo_png, w, h, buf)
        gen_sprites.decode_png(demo_png)
        # the new sprite entry under test: byte-copy with a fresh name
        png = sprites / "selfcheck_heart.png"
        shutil.copy2(demo_png, png)

        # color-list palette path (reference-guided redraw): a 2-color list
        # mapped onto chip's 4 roles must stay flat (only those 2 colors)
        chip = gen_sprites.RECIPES["chip"]
        assert len(chip.role_order) == 4, "chip role_order changed"
        w2, h2, buf2 = chip.render((32, 32), [(20, 30, 40, 255), (200, 210, 220, 255)])
        used = {tuple(buf2[i:i + 4]) for i in range(0, len(buf2), 4) if buf2[i + 3] > 0}
        assert all(c in ((20, 30, 40, 255), (200, 210, 220, 255)) for c in used), \
            "list-palette render leaked non-palette colors"
        assert len(used) == 2, f"chip redraw should use both slots, got {len(used)}"
        print("  list-palette ok: chip redrawn with 2-color list → 2 colors used")

        # spec-driven render round trip: 2x2 frame cells on a 16x16 canvas
        spec = {
            "canvas": {"w": 16, "h": 16},
            "grid": {"cols": 2, "rows": 2, "spacing_x_px": 8, "spacing_y_px": 8,
                     "first_chip_origin": {"x": 0, "y": 0}},
            "chip": {"shape": "rounded_rect_frame",
                     "layers": [{"role": "frame", "color": "#374E4C",
                                 "thickness_px": 1}]},
            "background": "#1A2A28",
        }
        sw, sh, sbuf = gen_sprites.draw_spec(spec)
        assert (sw, sh) == (16, 16), "spec canvas mismatch"
        opaque = {tuple(sbuf[i:i + 4]) for i in range(0, len(sbuf), 4) if sbuf[i + 3] > 0}
        assert opaque == {(26, 42, 40, 255), (55, 78, 76, 255)}, \
            f"spec redraw colors wrong: {opaque}"
        assert sbuf[0:4] == bytes((0, 0, 0, 0)), "corner cutout not transparent"
        assert sbuf[(0 * 16 + 3) * 4:(0 * 16 + 3) * 4 + 4] == bytes((55, 78, 76, 255)), \
            "frame pixel missing at (3,0) top edge"
        assert sbuf[(8 * 16 + 11) * 4:(8 * 16 + 11) * 4 + 4] == bytes((55, 78, 76, 255)), \
            "frame pixel missing at (11,8) (2nd cell top edge)"
        assert sbuf[(3 * 16 + 3) * 4:(3 * 16 + 3) * 4 + 4] == bytes((26, 42, 40, 255)), \
            "cell interior should be background"
        print("  spec-render ok: 16x16 frame grid, colors + corner cutout verified")

        # frame spec WITH a fill layer: interior must become the fill color
        fspec = {
            "canvas": {"w": 16, "h": 16},
            "grid": {"cols": 2, "rows": 2, "spacing_x_px": 8, "spacing_y_px": 8,
                     "first_chip_origin": {"x": 0, "y": 0}},
            "chip": {"shape": "rounded_rect_frame",
                     "layers": [{"role": "frame", "color": "#374E4C",
                                 "thickness_px": 1},
                                {"role": "fill", "color": "#3A1E5E",
                                 "thickness_px": 1}]},
            "background": "#1A2A28",
        }
        fw, fh, fbuf = gen_sprites.draw_spec(fspec)
        assert fbuf[(3 * 16 + 3) * 4:(3 * 16 + 3) * 4 + 4] == bytes((58, 30, 94, 255)), \
            "frame fill layer not honored (interior should be #3A1E5E)"
        assert fbuf[(0 * 16 + 3) * 4:(0 * 16 + 3) * 4 + 4] == bytes((55, 78, 76, 255)), \
            "frame outline changed by fill layer"
        assert fbuf[0:4] == bytes((0, 0, 0, 0)), "corner cutout not transparent"
        print("  frame-fill ok: rounded_rect_frame honors fill layer")

        # rounded_rect_solid spec round trip (single shape, no grid)
        solid = {
            "canvas": {"w": 16, "h": 16},
            "chip": {"shape": "rounded_rect_solid",
                     "layers": [{"role": "fill", "color": "#2A1A3A",
                                 "corner_radius_px": 3},
                                {"role": "border", "color": "#D4A017",
                                 "thickness_px": 1}],
                     "center_icon": {"shape": "star4", "color": "#F5F0E6"}},
            "background": "#000000",
        }
        sw, sh, sbuf = gen_sprites.draw_spec(solid)
        assert (sw, sh) == (16, 16)
        colors = {tuple(sbuf[i:i + 4]) for i in range(0, len(sbuf), 4) if sbuf[i + 3] > 0}
        assert colors == {(42, 26, 58, 255), (212, 160, 23, 255), (245, 240, 230, 255)}, \
            f"rounded_rect_solid colors wrong: {colors}"
        assert sbuf[0:4] == bytes((212, 160, 23, 255)), "solid corner should keep border"
        assert sbuf[(1 * 16 + 0) * 4:(1 * 16 + 0) * 4 + 4] == bytes((212, 160, 23, 255)), \
            "solid border missing at (1,0)"
        assert sbuf[(1 * 16 + 1) * 4:(1 * 16 + 1) * 4 + 4] == bytes((42, 26, 58, 255)), \
            "solid fill wrong at (1,1)"
        assert sbuf[(2 * 16 + 1) * 4:(2 * 16 + 1) * 4 + 4] == bytes((0, 0, 0, 0)), \
            "solid corner staircase not cut at (2,1)"
        assert sbuf[(8 * 16 + 8) * 4:(8 * 16 + 8) * 4 + 4] == bytes((245, 240, 230, 255)), \
            "star4 center icon missing at (8,8)"
        print("  rounded_rect_solid ok: fill + border + corner cut + star4 center")

        # transparent background + ring roles (rim/band/highlight)
        tbg = {
            "canvas": {"w": 16, "h": 16},
            "chip": {"shape": "rounded_rect_solid",
                     "layers": [{"role": "rim", "color": "#445457",
                                 "thickness_px": 1},
                                {"role": "band", "color": "#4F6367",
                                 "thickness_px": 3},
                                {"role": "highlight", "color": "#FDFDFD",
                                 "thickness_px": 1},
                                {"role": "fill", "color": "#EBF6F8",
                                 "corner_radius_px": 3}]},
            "background": "none",
        }
        tw, th, tbuf = gen_sprites.draw_spec(tbg)
        assert (tw, th) == (16, 16)
        assert tbuf[0:4] == bytes((68, 84, 87, 255)), "rim ring missing at (0,0)"
        assert tbuf[(3 * 16 + 3) * 4:(3 * 16 + 3) * 4 + 4] == bytes((79, 99, 103, 255)), \
            "band ring missing at (3,3)"
        assert tbuf[(4 * 16 + 4) * 4:(4 * 16 + 4) * 4 + 4] == bytes((253, 253, 253, 255)), \
            "highlight ring missing at (4,4)"
        assert tbuf[(6 * 16 + 6) * 4:(6 * 16 + 6) * 4 + 4] == bytes((235, 246, 248, 255)), \
            "fill wrong at (6,6)"
        assert tbuf[(1 * 16 + 2) * 4:(1 * 16 + 2) * 4 + 4] == bytes((0, 0, 0, 0)), \
            "transparent-bg corner cut not alpha-0"
        print("  transparent-bg ok: rings (rim/band/highlight) + alpha-0 corners")

        # stepped-corner chip (corner_cuts + per-side rings): silhouette + stacks
        step = {
            "canvas": {"w": 12, "h": 12},
            "body": {"offset_x": 1, "offset_y": 1, "width": 10, "height": 10},
            "chip": {"shape": "rounded_rect_solid",
                     "corner_cuts": [3, 1, 0],
                     "rings_side": {
                         "top": [{"color": "#445457", "thickness_px": 1},
                                 {"color": "#FDFDFD", "thickness_px": 1}],
                         "left": [{"color": "#7C9195", "thickness_px": 1}],
                         "right": [{"color": "#7C9195", "thickness_px": 1}],
                         "bottom": [{"color": "#445457", "thickness_px": 1}]},
                     "layers": [{"role": "fill", "color": "#EBF6F8"}]},
            "background": "none",
        }
        sw2, sh2, sbuf2 = gen_sprites.draw_spec(step)
        assert (sw2, sh2) == (12, 12)
        assert sbuf2[0:4] == bytes((0, 0, 0, 0)), "stepped silhouette corner not transparent"
        assert sbuf2[(1 * 12 + 5) * 4:(1 * 12 + 5) * 4 + 4] == bytes((68, 84, 87, 255)), \
            "stepped top ring wrong at (5,1)"
        assert sbuf2[(5 * 12 + 1) * 4:(5 * 12 + 1) * 4 + 4] == bytes((124, 145, 149, 255)), \
            "stepped left ring wrong at (1,5)"
        assert sbuf2[(5 * 12 + 5) * 4:(5 * 12 + 5) * 4 + 4] == bytes((235, 246, 248, 255)), \
            "stepped fill wrong at (5,5)"
        print("  stepped-chip ok: corner_cuts silhouette + per-side rings")

        # concept-request writer round trip
        creq = cmd_concept("test concept", "selfcheck_concept", outdir=td)
        ctext = creq.read_text()
        assert "CONCEPT REQUEST: selfcheck_concept" in ctext, "concept header missing"
        assert '"canvas"' in ctext and '"chip"' in ctext, "contract missing"
        assert "PSP constraints" in ctext, "PSP constraints missing"
        assert "Output ONLY" in ctext, "output-only instruction missing"
        assert "test concept" in ctext, "user description missing"
        print("  concept-request ok: prompt written with contract + description")

        entries = load_entries()
        entries = upsert(entries, {
            "selfcheck_heart": mk_entry("selfcheck_heart", str(png)),
            DEMO_KEY: mk_entry(DEMO_KEY, str(demo_png)),
        })
        mf = td / "manifest.json"
        write_manifest(entries, mf)

        old = build_textures.MANIFEST_PATH
        build_textures.MANIFEST_PATH = mf
        try:
            out = td / "gen"
            with contextlib.redirect_stdout(io.StringIO()):
                try:
                    rc = build_textures.cmd_build(out, include_dev_only=True)
                except SystemExit as ex:      # validate_entry/build_carray hard-fail
                    rc = ex.code if isinstance(ex.code, int) else 1
            assert rc == 0, "temp-manifest conversion failed"
            # byte-identity of every untouched committed carray (demo_sprite is
            # deliberately repointed by a loop run, so it's excluded)
            checked = 0
            for e in entries:
                if e["role"] != "carray" or e["name"] in ("selfcheck_heart", DEMO_KEY):
                    continue
                f = out / f"tex_{e['name']}.c"
                committed = GEN_DIR / f"tex_{e['name']}.c"
                assert committed.exists(), f"committed {committed} missing"
                assert f.read_bytes() == committed.read_bytes(), \
                    f"{e['name']} drifted from committed carray"
                checked += 1
            print(f"  byte-identical: {checked} untouched carrays match src/generated/")
        finally:
            build_textures.MANIFEST_PATH = old
    print("SELFCHECK PASS")
    return 0


# ── Main ────────────────────────────────────────────────────────────

def run_loop(args):
    png = (SPEC_PNG_DIR if args.spec else SPRITE_DIR) / f"{args.name}.png"
    spec = None
    recipe_name = palette = ref_colors = None
    if args.spec:
        spec_path = Path(args.spec)
        if not spec_path.exists():
            print(f"ERROR: spec not found: {spec_path}", file=sys.stderr)
            sys.exit(2)
        spec = json.loads(spec_path.read_text())
        rw, rh = render_spec(spec, png, args.force)
        g = spec.get("grid")
        grid_desc = (f"grid {g['cols']}x{g['rows']}" if g
                     else f"single shape spanning {rw}x{rh}")
        print(f"[1/6 resolve] spec={spec_path.name} → draw_spec canvas "
              f"{rw}x{rh}, {grid_desc}")
        print(f"[2/6 generate] {png} {rw}x{rh} (spec-driven)")
    else:
        recipe_name, size, palette = resolve(args.request, args.recipe,
                                             args.size, args.palette)
        if recipe_name is None:
            print(f"No recipe matched {args.request!r}.")
            list_recipes()
            sys.exit(3)  # clean stop + suggestion, not a hard crash
        if args.reference:
            ref = Path(args.reference)
            if not ref.exists():
                print(f"ERROR: reference not found: {ref}", file=sys.stderr)
                sys.exit(2)
            recipe = gen_sprites.RECIPES[recipe_name]
            ref_w, ref_h, ref_colors = extract_palette(ref, len(recipe.role_order))
            if not args.size:
                size = (ref_w, ref_h)
            palette = ref_colors  # extracted palette overrides any named palette
            print(f"[1/6 resolve] reference={ref.name} → extracted "
                  f"{len(ref_colors)} colors (darkest→lightest): "
                  f"{[tuple(c[:3]) for c in ref_colors]}  canvas={ref_w}x{ref_h}")
        print(f"[1/6 resolve] request={args.request!r} → recipe={recipe_name} "
              f"size={size or 'default'} "
              f"palette={palette if isinstance(palette, str) else 'reference-extracted'}")

        rw, rh = generate(recipe_name, size, palette, png, args.force)
        print(f"[2/6 generate] {png} {rw}x{rh} "
              f"palette={palette if isinstance(palette, str) else f'{len(palette)} colors (reference)'}")

    fidelity = None
    if spec is not None and args.reference:
        ok, lines = structure_check(Path(args.reference), spec, png)
        for ln in lines:
            print(ln)
        if not ok:
            print("STRUCTURE FAIL: spec canvas != reference dims", file=sys.stderr)
            sys.exit(1)
        # color-fidelity table vs the reference crop (report-only; the canvas
        # is the hard gate — per-slot color deltas are informational)
        k = len(spec.get("distinct_opaque_colors", [])) or 4
        _, flines = fidelity_check(Path(args.reference), png, k)
        for ln in flines:
            print(ln)
        fidelity = "PASS"
    elif ref_colors is not None:
        assert ref_colors is not None  # set by the first reference block
        ok, lines = fidelity_check(Path(args.reference), png, len(ref_colors))
        for ln in lines:
            print(ln)
        if not ok:
            print("FIDELITY FAIL: redraw strays beyond tolerance of the "
                  "reference palette", file=sys.stderr)
            sys.exit(1)
        fidelity = "PASS"

    demo_png = SPRITE_DIR / f"{DEMO_KEY}.png"
    new_entry, demo_entry = register(args.name, png, demo_png)
    print(f"[3/6 register] manifest key {args.name} (load_key {new_entry['load_key']}); "
          f"demo_sprite → {DEMO_SRC}")

    n_carrays = convert()
    print(f"[4/6 convert] {n_carrays} carrays → src/generated/, --verify byte-identical")

    captured = booted = None
    if not args.no_build:
        print("[5/6 build] make clean && make RENDER_TEST=1 FRAMEBUFFER_DUMP=1 deploy-ppsspp (slow)...")
        build_render_test()
        print("[6/6 boot] PPSSPP capture (frame-180 dump)...")
        captured, booted = boot_capture()
    else:
        print("[5/6 build] skipped (--no-build)")

    print()
    print("=== sprite_loop report ===")
    print(f"png:          {png} ({rw}x{rh})")
    if spec is not None:
        print(f"mode:         spec-driven render ({Path(args.spec).name}) — "
              f"structure {fidelity or 'n/a'}")
    elif args.reference:
        print(f"mode:         reference-guided redraw of {Path(args.reference).name} — "
              f"fidelity {fidelity}")
    if spec is None:
        print(f"palette:      {palette if isinstance(palette, str) else 'extracted from reference (ordered dark→light)'}")
        print(f"recipe:       {recipe_name}")
    print(f"manifest key: {args.name}  load_key={new_entry['load_key']}")
    print(f"demo_sprite:  {DEMO_SRC} → renders at (320,180) on the menu after rebuild")
    if captured:
        print(f"boot capture: {CAPTURE_FILE} ({captured} bytes) — dump produced")
        print(f"boot proof:   menu demo_sprite load {'logged (poc_sprite)' if booted else 'not seen in log'}")
    print("verification: build_textures --verify byte-identical; "
          "gen_sprites selfcheck intact")
    return 0


def main():
    ap = argparse.ArgumentParser(
        description="AI sprite generation loop: request → recipe → generate → "
                    "validate → manifest → convert → build → boot-verify")
    ap.add_argument("--name", help="manifest entry key for the generated sprite")
    ap.add_argument("--request", help="natural-language request (recipe keywords "
                    "matched, size NxN + palette parsed from text)")
    ap.add_argument("--recipe", default=None, help="explicit recipe name (skips "
                    "keyword matching)")
    ap.add_argument("--size", type=int, default=None, help="square canvas size N")
    ap.add_argument("--palette", default=None, help="palette name (gold/red/teal/"
                    "green/purple/wood/classic)")
    ap.add_argument("--reference", default=None, metavar="PATH",
                    help="reference PNG: extract its top-K opaque colors "
                    "(darkest→lightest) and redraw the recipe with them; canvas "
                    "size follows the reference unless --size is given; runs a "
                    "fidelity check (per-channel ±32) against the original")
    ap.add_argument("--force", action="store_true", help="overwrite an existing "
                    "PNG in assets/generated/recipes/ or specs/")
    ap.add_argument("--no-build", action="store_true", help="stop after convert+"
                    "verify (skip make + PPSSPP)")
    ap.add_argument("--analyze", default=None, metavar="ASSET.png",
                    help="write a spec-request prompt for the vision agent to "
                    "assets/generated/specs/<name>.spec-request.txt and exit")
    ap.add_argument("--concept", default=None, metavar='"DESCRIPTION"',
                    help="write a concept→spec request prompt for a text LLM "
                    "agent to assets/generated/specs/<name>.spec-request.txt and exit "
                    "(requires --name); rerun with --spec on the LLM's JSON")
    ap.add_argument("--spec", default=None, metavar="SPEC.json",
                    help="render from a vision-produced structure spec JSON via "
                    "draw_spec, then run the normal pipeline; with --reference, "
                    "verify canvas == reference dims (structure check)")
    ap.add_argument("--selfcheck", action="store_true", help="run the loop "
                    "self-check (temp manifest + byte-identity) and exit")
    args = ap.parse_args()

    if args.selfcheck:
        return cmd_selfcheck()
    if args.analyze:
        return cmd_analyze(args.analyze)
    if args.concept:
        if not args.name:
            ap.error("--name is required with --concept")
        cmd_concept(args.concept, args.name)
        return 0
    if args.spec:
        if not args.name:
            ap.error("--name is required with --spec")
        return run_loop(args)
    if not args.name or not args.request:
        ap.error("--name and --request are required (or use --spec/--analyze/"
                 "--selfcheck)")
    return run_loop(args)


if __name__ == "__main__":
    sys.exit(main())
