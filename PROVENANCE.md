# Provenance

**Current** — one row per path group: what it is, whose it is, and the evidence. Checkable
facts, so that a reader can judge the claim rather than take it.

This file exists because the licence position rests on it. The repository is published under
**all rights reserved** rather than an open-source licence (see [README.md](README.md#license)),
and that narrower claim is only credible if the tree says, item by item, what came from where.
The legal analysis written for counsel stays private; this table is the half that publishes.
Nothing here is legal advice.

Path groups that are game-derived are written as plain text rather than code spans. The
documentation gate resolves every backticked repo path, and those groups are deliberately not in
the tree — a code span would be a broken reference by design.

## Method

Four tests, strongest first. A filename is never evidence on its own.

1. **Byte identity** — SHA-256 of each tracked image against every PNG in the game archive.
2. **Pixel identity** — decode both, compare RGBA buffers; where sizes differ, composite over a
   flat colour, resize, and measure mean absolute error plus 32×32 thumbnail correlation. A
   redraw scores low on both; a resample scores ≥0.99.
3. **Generator replay** — run the repository's own committed generator and diff its output
   against the tracked file.
4. **History** — `git log --diff-filter=A/-D/-R` for how the file arrived, plus the change
   records that name it.

The comparison archive is a legitimately obtained copy of Balatro (V0.11), supplied locally and
never committed. Where a row says "the archive", that copy is what it was measured against.

## In the tree

| Path group | What it is | Verdict | Evidence |
|---|---|---|---|
| `src/`, `tests/`, `docs/`, `scripts/`, `tools/`, `Makefile` | the C port, its suites, its documentation, its build and asset tools | **ours** | authored here. The port's own provenance is in [The port itself](#the-port-itself), which is the part this table cannot call settled |
| `assets/generated/` | 64 files: sprite recipes, loop specs, UI panels, and the PSP output of the SVG pipeline | **generated** | `tools/gen_sprites.py` (recipes), `tools/sprite_loop.py` (specs), `tools/svg2psp.sh` (svg-out), `tools/generate_ui_assets.py` (ui) |
| `assets/generated/svg/` | 16 authored SVG sources | **ours** | hand-authored; `scripts/check-asset-pipeline.py` guarantees each maps to an output |
| `assets/originals/` — the five UI panels: editions, shop background pattern, shop inner panel, rounded rect, rounded rect border | 5 PNG | **generated** | written by `tools/generate_ui_assets.py`; `make check-ui-asset-drift` passes 20/20 by pixel on this tree. The names imitate Balatro's; the pixels are a redraw |
| `assets/originals/rounded_rect_white.png` | 1 PNG, 135 bytes | **ours** (orphan) | produced by no tool (CHG-1328). The runtime draws this texture itself in `src/graphics_procedural.c`, so the file is unused |
| `assets/originals/felt_paint.png`, felt_boss.png, felt_pack.png and their `.t8` companions | 3 PNG + 3 palettised tiles | **generated** | `tools/gen_felt_texture.py`, which evaluates the reference's per-pixel felt shader offline (CHG-2688); boss and pack are the same tool with their own palettes (`72e05c85`, #2817). Regeneration is pixel-identical and the shipped `.t8` tiles are byte-identical |
| `assets/originals/splash_square.png`, `.t8` | 1 PNG + 1 palettised tile | **generated** | `tools/gen_splash_texture.py --square` (CHG-2688): the splash shader's field baked offline, because the GE has no fragment stage. Pixel-identical on regeneration; the `.t8` is byte-identical |
| `assets/runtime/fonts/`, `tests/font_atarismall.fnt` | 12 + 2 files: BMFont atlases | **ours — provenance unresolved** | no generator in the tree. Face names are Daniel Linssen's (`m6x11`, `m3x6`, `m5x7`, `AtariSmall`); the game archive ships `m6x11plus.ttf` and credits the same typeface. No glyph bitmap matched a render of that font, so derivation is neither proven nor excluded. Flagged, not settled |
| `assets/originals/guidb/manifest.json`, `assets/originals/guidb/palette.json` | scraper output: capture URLs, titles, tags, OCR text, median colours | **derived metadata, no pixels** | added by `bb69a7ba`. The JPEGs it describes are gitignored; no image bytes are tracked. Whether the JSON itself publishes belongs to the exclusions ticket (#2609) |
| `assets/manifest.json`, `assets/settings.ini` | build inputs | **ours** | authored here |
| `assets/originals/user-provided/` | policy text, and the place a local copy goes | **ours** | text only. Its README points at a setup script that does not exist and at a directory that differs from the ignore rule — a known broken path, on the exclusion ticket |
| `docs/architecture/sidebar_migration_wireframe.png` | 1500×660 wireframe | **ours** | attached by `f943d792` for the sidebar migration plan; not a capture |
| `sprite_poc/framebuffer.png` | on-device render dump | **generated** | the sprite POC's own framebuffer, 26 colours, all procedural |
| `Balatro V0.11/README.md` | how to supply the game archive | **ours** | the archive itself is gitignored and never committed |

Nothing tracked in this repository is audio or video: `git ls-files` names no `.ogg`, `.wav`,
`.mp3` or `.mp4` at all.

## Not in the tree — removed before publication

These were tracked, and the evidence says they are Balatro's. They are excluded from the public
tree (#2609, and the save state under #2633) and are supplied by the builder's own copy instead —
see [What a build takes from your copy](#what-a-build-takes-from-your-copy). The save state is the
one group a builder captures rather than supplies: it is produced locally by
`tests/integration/save_states/`'s pipeline and never committed.

| Path group | What it was | Verdict | Evidence |
|---|---|---|---|
| assets/originals/atlases/ | 16 PNG tiles | **derived** | byte-identical to a replay of `tools/split_atlases.py` against the archive's four 1x sheets; committed by `9c9ac05e` ("commit generated atlas tiles + split tool + manifest") |
| assets/originals/textures/ — 9 sheets | 9 PNG | **derived** | pixel-identical to the archive's 1x file of the same name (`Enhancers`, `ShopSignAnimation`, `balatro`, `chips`, `icons`, `playstack-logo`, `stickers`, `tags`, `ui_assets`); `playstack-logo.png` is also SHA-256 identical |
| assets/originals/textures/ — 7 downscales | 7 PNG | **derived** | the same art resampled (e.g. `Jokers` 239×512 against the archive's 710×1520); thumbnail correlation 0.994–0.998 |
| assets/originals/textures/localthunk-logo-512.png, localthunk-logo-psp.png | 2 PNG | **derived** | exactly a LANCZOS downscale of the archive's `localthunk-logo.png` (MAE 0.0); CHG-1751 records the recipe |
| assets/originals/textures/Jokers_0_0.png | 1 PNG | **derived** (duplicate) | SHA-256 identical to assets/originals/atlases/Jokers_0_0.png — the same tile stored twice |
| assets/PIC1.PNG, assets/ICON0.PNG | 2 PNG | **derived** | `80a1ddac` — "use official Balatro press kit for PSP icon/background"; no longer packed into the EBOOT since #2634 (the icon and background are generated from our own SVGs — see `docs/ASSETS.md`), and still excluded by #2609 |
| assets/PIC1_converted.png, assets/ICON0_converted.png | 2 PNG | **derived** (re-encode) | the same content re-saved for emulator compatibility (`8b48ec81`) |
| docs/images/ | 3 PNG, gameplay screenshots | **derived** | captures of the port drawing the art above; moved there by `de340091` (CHG-1723). A template match of the port's own frame finds its subject inside them |
| tests/integration/save_states/states/ | 1 `.ppst`, 4.91 MiB on disk / 40,493,935 B inflated | **derived** | a zstd dump of guest RAM, not a pointer table: the 16 atlas carrays sit in it as one contiguous 8 MiB block, a 512 KiB `Enhancers` sheet unswizzles back to the archive's PNG (MAE 2.43/255), and 62,494 B of intact Ogg pages carry game audio the repo tracks nowhere else (#2633) |
| tests/integration/golden/ | 34 PNG dumps + 34 raw buffers | **generated by our build, depicting game art** | framebuffer dumps of screens that draw the derived art. Reproducible only from a build that already holds it, so they cannot ship |

## What a build takes from your copy

The build needs 20 game-derived files: the 16 atlas tiles, plus `BlindChips.png`, `chips.png`,
`ShopSignAnimation.png` and the pre-scaled Localthunk logo. One explicit step produces them, from
the copy you supply:

```sh
# put your own game.love at "Balatro V0.11/game.love" (gitignored), then
make assets-from-game

# or point it at the archive you already have
make assets-from-game LOVE_ARCHIVE=/path/to/your/game.love
```

The output lands in `assets/originals/`, is gitignored, and is pinned by
`assets/originals/expected.sha256` — hashes we own, over art we do not. `make
check-assets-reproducible` re-derives into a scratch directory and compares, and says plainly
when there is no archive to derive from. Nothing auto-derives: a missing file is answered by a
pointer to this step, not by a silent download.

## The port itself

The project's lineage, in the commits that show it. It began on 2025-09-27 as `PSPalatro`, a
limited PSP implementation of Balatro: the repository's **first commit** (`91e29864`) is authored
by **InternalRegister** and carries that original README. The October 2025 work is authored by
**Wheeler / GreenNinja2525**. The C tree published here is a rewrite authored by **Shawes**
from late 2025 onwards, and the great majority of its commits are his. So the authorship claim in
[NOTICE](NOTICE) is about *this* tree; the two earlier authors are credited for the port that
preceded it, not relabelled as authors of code they did not write.

The C is hand-written, and it is not a clean-room reimplementation. It was written against the
game's extracted Lua: `src/` carries comments of the form `card.lua:4529-4533` naming the file
and line range each function was translated from, and the module names mirror the Lua modules
(`challenge.c` ↔ `challenges.lua`, `tag.c` ↔ `tag.lua`, and so on). Those citations stay. They
are the engineering record, and a tree that removed its own paper trail would read as
concealment.

Whether that makes part of the port a derivative work of Balatro's code is a question about
substantial similarity of protectable expression. It is open, it needs a lawyer, and
[README.md](README.md#license) says so rather than answering it.

## How to check this yourself

```sh
# 1. the derived set is not tracked: this prints nothing on a clean public tree
git ls-files 'assets/**' 'tests/integration/golden/**'

# 2. the port's citations to the game's Lua
grep -rE "[a-z_]+\.lua:[0-9]" src/ | head

# 3. the derivation output, against a pin we own (skips cleanly without a copy)
make check-assets-reproducible

# 4. our generated panels are their own pixels, not a copy of anything
make check-ui-asset-drift

# 5. nothing tracked is byte-identical to a PNG in your own archive
python3 - <<'PY'
import hashlib, os, subprocess, zipfile
h = lambda b: hashlib.sha256(b).hexdigest()
archive = os.environ.get("LOVE_ARCHIVE", "Balatro V0.11/game.love")
with zipfile.ZipFile(archive) as z:
    game = {h(z.read(n)) for n in z.namelist() if n.endswith(".png")}
for t in subprocess.check_output(["git", "ls-files", "*.png", "*.PNG"], text=True).split():
    if h(open(t, "rb").read()) in game:
        print("IDENTICAL", t)
PY
```

## Limits

- The comparison archive is one licensed retail copy, which carries a 1x texture tree. A build
  that also ships 2x art would change the resample factors, not any verdict above.
- The font atlases are the one open question, and they are stated as unresolved rather than
  classified. No generator, no byte or pixel match, a face name shared with a font the game
  ships.
- The `guidb` JSON is classified "derived metadata": its text and colours describe copyrighted
  screenshots but no image bytes are committed, so its exposure differs in kind from the art and
  its exclusion is a separate decision.
