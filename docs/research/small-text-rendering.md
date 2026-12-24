---
type: doc
status: reference
area: research
tags: [font, research, small-text]
---

# Small-text rendering on the 480×272 screen — m6x11plus.ttf and alternatives

**Reference** — research pass for issue #2951 (2026-12-21). All numbers below were produced by
the experiments in `build/research/` (gitignored, throwaway) on the host and in one PPSSPP
software-renderer probe; none of this has shipped. It answers one question: for roughly
8–16 px text on the PSP's 480×272 screen, how should `m6x11plus.ttf` (and its alternatives) be
rasterised to remove the grayscale halo without losing readability?

## 1. Question and context

What the tree has today (verified, not assumed):

- Six BMFont roles (`src/types.h:448-454`, `src/graphics.c:85-93`): `FONT_ROLE_TINY` =
  AtariSmall 3×6 (`lineHeight 7`, `base 6`), `SMALL`/`BODY` = `font_6x11` (`lineHeight 11`,
  `base 8`), `MED` = `font_5x7` (`lineHeight 12`, `base 10`), `LARGE` = `font_22px`
  (`lineHeight 21`, `base 16`), `TITLE` = `font_33px` (`lineHeight 32`, `base 23`); `font_3x6`
  points at a missing `font_3x6_0.png` (a `font_3x6.png` exists; the names do not match) and is
  unused (`assets/runtime/fonts/font_3x6.fnt:6`).
  Every atlas PNG has only `alpha ∈ {0, 255}` (checked with `magick … -alpha extract`; histogram
  has exactly two buckets per file).
- The BMFont renderer samples them `GU_NEAREST` (`src/graphics_text.inc:30`) but draws each
  glyph at `roundf(glyph_w * scale) × roundf(glyph_h * scale)` (`src/graphics_text.inc:52-55`)
  for fractional `text_size` values (`docs/design/font-hierarchy.md:32-46`, 0.5–1.2).
- Upstream Balatro ships one TTF, `resources/fonts/m6x11plus.ttf`, loaded by
  `game.lua:958-962` and rendered through LÖVE's FreeType rasteriser.
- The throwaway prototype (branch `prototype/2951-ttf-font`, not merged to main) rasterises
  ASCII 32–126 with stb_truetype at `{8, 10, 11, 14, 16, 22, 33}` px into RGBA atlases
  (`GU_PSM_8888`, `src/graphics.c:426-440`) and draws them with the production
  `graphics_draw_quad`. Measured in PPSSPP (`build/proto-ttf-out/stats.txt`): 7 sizes, 651
  glyphs, 336 KB of RGBA atlases, 65 ms boot cost (load 5 + raster 54 + upload 5; software
  renderer).
- The prototype image showed a grayscale "glow" around every TTF glyph. Raw framebuffer
  analysis of `build/proto-ttf-out/proto.raw` confirmed 333/333 lit pixels partial at 11 px and
  83.1 % partial at 22 px — but also 60.2 % partial at **16 px**, which the rasteriser renders
  100 % solid on the host. That discrepancy is the first clue (see §3.2).

## 2. Method and sources

| Tool | Version / source | Used for |
|---|---|---|
| TTF parser | Python `struct`, `m6x11plus.ttf` (35,065 B) | table directory, `cmap`, `glyf` points, `hmtx`/`hhea` |
| stb_truetype | `<local>/pspdev/psp/include/stb_truetype.h` v1.26, default `STBTT_RASTERIZER_VERSION 2` (`:1118-1119`); re-run with `1` | coverage dumps + stats, sizes 6–64 px, ASCII 32–126 |
| FreeType | 2.15.0 (Homebrew), `build/research/ft_exp.c` | grayscale native / no-hint / autohint / light + stem-darkening off, and 1-bit monochrome variants, same sizes |
| PPSSPP probe | software renderer, 4 s headless run | prototype framebuffer with `LINEAR` vs a copy with only the filter changed to `NEAREST` (`build/research/psp_probe/`) |
| LÖVE 11.4 source | `love2d/love` tag `11.4`, files cached in `build/research/love/` | what Balatro's font path actually executes |
| Balatro unpacked | `<local>/.balatro-ref/game_unpacked` | `game.lua`, `main.lua`, `conf.lua`, `globals.lua`, `engine/text.lua`, `engine/ui.lua` |
| FreeType / msdfgen docs | `freetype.h` from the Homebrew install; FreeType's CHANGES file; `msdfgen` README; Valve 2007 SDF paper | hinting, stem darkening, LCD, gamma, SDF scope |
| stb_truetype header comments | `stb_truetype.h:232-234`, `:3495-3500` | "anti-aliased, not hinted"; rasteriser v1 vs v2 |

Host experiments reproduced the prototype's rasteriser call sequence exactly
(`stbtt_ScaleForPixelHeight(px)` → `stbtt_GetCodepointBitmapBox` → `stbtt_MakeCodepointBitmap`,
`proto_main.c:148-243`). "Ideal" below means **exact area coverage** at size *s*: the 16 px
pixel-perfect bitmap box-downsampled by *s*/16 (valid because every outline is a rectilinear
polygon on the 64-unit grid, §3.1), binarised at ≥ 0.5 coverage. "IoU" is intersection-over-union
of the candidate's 1-bit mask against that ideal mask in the glyph frame (pen origin, baseline),
averaged over ASCII 33–126. "Ink mass" is `sum(alpha)/255`; the mass ratio is candidate pixels ÷
ideal mass.

## 3. Findings

### 3.1 m6x11plus.ttf is a 64-unit-grid pixel font; its native sizes are multiples of 16 px

Parsed table directory (11 tables: `DSIG OS/2 cmap glyf head hhea hmtx loca maxp name post`):
`unitsPerEm = 1024`, `ascender = 768`, `descender = -256`, `lineGap = 0`, `numGlyphs = 226`, 225
mapped codepoints (ASCII U+0020–005F and U+0061–007E, U+000D, 130 Latin / Latin Extended-A
codepoints and U+03BC; U+2014, U+2026, U+2190, U+2192, U+203A, U+2019, U+201C, U+201D, U+20AC,
U+2605 and U+2665 are absent). **No `fpgm`, `prep`, `cvt `, `gasp`, `kern` or `GPOS` tables.**
`glyf` contains
**no composite glyphs and zero off-curve points**, and every point coordinate is a multiple of
64: `0 off-64-grid points`. Bounds across mapped glyphs: x 0…640, y −320…832. In other words a
"design pixel" is 64 units = 1/16 em, the em box is 16×16 design pixels, and the font has no
TrueType instructions to run. (Name table: "m6x11plus", Daniel Linssen, "Free to use with
attribution".)

Consequence: at 16 px, scale = 16/1024 = 1/64, every edge lands on a pixel boundary, and
stb_truetype's coverage is **exactly 0 or 255**. Same at 32, 48, 64. Full ASCII 32–126 run with
the prototype's default `STBTT_RASTERIZER_VERSION 2` (the header's v1 uses 5/15-sample vertical
supersampling instead of analytic coverage, `stb_truetype.h:3495-3498`; on this font v1 differs
in coverage detail — up to 4.5 pp solid at 23 px — but is also 100 % solid at 16/32/48/64):

| px | lit px | solid (≥240) % | exact 255 % | intermediate % | mean alpha of lit | partial px |
|---:|---:|---:|---:|---:|---:|---:|
| 6 | 958 | 0.10 | 0.00 | 98.64 | 122.1 | 958 |
| 7 | 1120 | 1.96 | 0.36 | 94.55 | 146.2 | 1116 |
| 8 | 1109 | 50.59 | 50.59 | 49.41 | 193.3 | 548 |
| 9 | 2125 | 18.45 | 17.18 | 71.20 | 126.8 | 1760 |
| 10 | 2259 | 20.10 | 19.43 | 78.00 | 148.1 | 1820 |
| 11 | 2924 | 28.56 | 26.57 | 65.83 | 138.1 | 2147 |
| 12 | 2798 | 32.24 | 32.24 | 67.76 | 172.4 | 1896 |
| 13 | 3384 | 27.78 | 26.92 | 68.50 | 167.2 | 2473 |
| 14 | 3866 | 31.79 | 30.73 | 67.41 | 169.8 | 2678 |
| 15 | 4223 | 35.38 | 32.30 | 61.61 | 178.4 | 2859 |
| **16** | 3361 | **100.00** | **100.00** | **0.00** | 255.0 | **0** |
| 17 | 5747 | 43.45 | 40.79 | 53.73 | 168.4 | 3403 |
| 18 | 6081 | 44.22 | 43.76 | 55.20 | 178.4 | 3420 |
| 19 | 6798 | 46.76 | 44.67 | 51.49 | 177.8 | 3761 |
| 20 | 7036 | 54.63 | 54.63 | 45.37 | 190.5 | 3192 |
| 22 | 8413 | 50.77 | 49.99 | 48.96 | 192.6 | 4207 |
| 24 | 8379 | 80.38 | 80.38 | 19.62 | 230.2 | 1644 |
| **32** | 13444 | **100.00** | **100.00** | **0.00** | 255.0 | **0** |
| 33 | 18022 | 64.59 | 63.74 | 34.51 | 202.3 | 6535 |
| 40 | 22371 | 87.75 | 87.75 | 12.25 | 239.5 | 2740 |
| **48** | 30249 | **100.00** | **100.00** | **0.00** | 255.0 | **0** |
| **64** | 53776 | **100.00** | **100.00** | **0.00** | 255.0 | **0** |

**Pixel-perfect sizes in 6–64 px: 16, 32, 48, 64 only** — exactly the multiples of 16. 24, 40
and 56 px (1.5×, 2.5×, 3.5×) are 80–91 % solid, not exact. The non-monotonic `lit px` column
(16 px has fewer lit pixels than 15 or 17) is the tell: at non-native sizes AA spills into extra
fringe pixels instead of covering the design cells. Every other size is mostly partial coverage
— that is the "halo" in §3.2.

### 3.2 The halo is inherent fractional-scale AA, and the prototype made it worse with LINEAR filtering

Two separate effects were conflated in the prototype observation:

1. **Rasteriser AA.** At 11 px (scale 11/16 = 0.6875 design px per pixel) only 26.6 % of lit
   pixels are exactly 255, 65.8 % sit in 16…239, 5.6 % below 16. At 22 px 50.0 % are exact.
   This is what an unhinted anti-aliased rasteriser must produce when a 16 px-grid design is
   drawn at a fractional scale — stb_truetype is explicitly "anti-aliased, not hinted"
   (`stb_truetype.h:232-234`). The same is true of FreeType's grayscale targets (§3.4).
2. **Prototype draw path.** `ttf_draw` calls
   `graphics_set_texture(f->tex, GRAPHICS_TEXTURE_FILTER_LINEAR)` (`proto_main.c:279`) and
   draws glyph quads at 1:1 texel size with corner UVs (`proto_main.c:286`). On the GE this
   bilinear sample blends each glyph texel with its transparent 1 px atlas padding. Probe
   result — same prototype source, only that constant changed to `GRAPHICS_TEXTURE_FILTER_NEAREST`,
   frame dumped through the prototype's own `dump_frame`, text "Rnd 12450", right-hand column,
   pure white = RGB `(255,255,255)`:

| px | LINEAR: lit / pure white / partial | LINEAR partial % | NEAREST: lit / pure white / partial | NEAREST partial % |
|---:|---|---:|---|---:|
| 8 | 131 / 0 / 131 | 100.0 | 103 / 63 / 40 | 38.8 |
| 10 | 237 / 0 / 237 | 100.0 | 225 / 44 / 181 | 80.4 |
| 11 | 333 / 0 / 333 | 100.0 | 305 / 87 / 218 | 71.5 |
| 14 | 441 / 0 / 441 | 100.0 | 383 / 123 / 260 | 67.9 |
| **16** | 417 / 166 / 251 | **60.2** | **338 / 337 / 1** | **0.3** |
| 22 | 944 / 160 / 784 | 83.1 | 843 / 432 / 411 | 48.8 |
| 33 | 1973 / 795 / 1178 | 59.7 | 1790 / 1159 / 631 | 35.3 |

At 16 px the host rasteriser emits 337 ink pixels for this string, every one 255 (checked from
`build/research/stbtt_glyphs.bin`); the NEAREST framebuffer has 337 pure-white pixels (+1 stray
from the 8 px label's descender in the crop). With LINEAR the same pixel-perfect atlas becomes
417 lit pixels, 60 % partial. **A `LINEAR` filter at 1:1 with integer texel UVs is not a
neutral choice on this path.** For comparison the host atlas for "Rnd 12450" at 11 px has 296
lit / 94 exact-255 / 202 partial (68.2 %); the NEAREST crop has 305 / 87 / 218 (71.5 %) and
includes a handful of pixels from the 8 px label's descender.

So the honest baseline for "11 px TTF" is the NEAREST column: ~72 % partial pixels, not 100 %.
Still too much glow for a pixel-font UI, which is the question §3.3 addresses.

### 3.3 Monochrome thresholding of the stb_truetype coverage removes the halo; 11 px is a good size, 12 and 20 px are not

Threshold sweep on stb_truetype coverage at 11, 12, 14, 16 px (glyph frames, ASCII 33–126;
`build/research/analyze.py`). Ratios are versus the exact-area ideal of §2:

| px | cutoff | lit px/glyph | ink mass ratio | IoU vs ideal | empty glyphs | glyphs <60 % ink |
|---:|---:|---:|---:|---:|---:|---:|
| 11 | 64 | 20.87 | 1.269 | 0.693 | 0 | 0 |
| 11 | 96 | 17.79 | 1.048 | 0.825 | 0 | 0 |
| **11** | **128** | **14.46** | **0.849** | **0.984** | **0** | **4** |
| 11 | 160 | 12.83 | 0.738 | 0.877 | 0 | 6 |
| 11 | 192 | 11.17 | 0.634 | 0.775 | 1 | 23 |
| 12 | 64 | 26.64 | 1.337 | 0.804 | 0 | 0 |
| 12 | 96 | 25.63 | 1.274 | 0.843 | 0 | 0 |
| 12 | 128 | 16.86 | 0.828 | 0.776 | 0 | 3 |
| 12 | 160 | 15.27 | 0.735 | 0.700 | 0 | 9 |
| 12 | 192 | 14.39 | 0.688 | 0.654 | 0 | 15 |
| 14 | 64 | 31.94 | 1.184 | 0.851 | 0 | 2 |
| 14 | 96 | 30.38 | 1.116 | 0.898 | 0 | 0 |
| **14** | **128** | **26.03** | **0.957** | **0.960** | **0** | **0** |
| 14 | 160 | 24.14 | 0.870 | 0.877 | 0 | 2 |
| 14 | 192 | 20.14 | 0.709 | 0.719 | 0 | 15 |
| 16 | any | 35.76 | 1.000 | 1.000 | 0 | 0 |

Reading the table:

- **At 11 px, cutoff 128 is the only clean choice**: IoU 0.984 against the ideal 50 % mask,
  no glyph empty; it thins strokes ~15 % versus ideal mass (drops the sub-50 % fringe). Lower
  cutoffs bolden text but pop whole 1 px fringes in: 96 keeps mass 1.05 yet IoU falls to 0.825
  because the added pixels are uneven. 160+ erodes thin glyphs (at 192 one glyph disappears,
  23 have <60 % ink — the 1 px '.' ',' ':' class).
- **At 14 px, 128 is also clean** (IoU 0.960, mass 0.957).
- **16 px needs no threshold at all** — every alpha is already 0 or 255.
- **12 px is a bad size for this font**: no cutoff exceeds IoU 0.884 (best 115, mass 1.15);
  edges fall on quarter-pixels so 1-bit loses or doubles rows. **20 px is equally bad** (best
  IoU 0.901 at cutoff 121).

Per-size best cutoff (search over 1–254, ASCII 33–126):

| px | best cutoff | best IoU | mass at best | IoU at 128 | mass at 128 | verdict |
|---:|---:|---:|---:|---:|---:|---|
| 7 | 118 | 0.992 | 1.13 | 0.954 | 1.06 | use only if desperate |
| 8 | **96 (≤96)** | **1.000** | 1.16 | 0.866 | 0.98 | exact half-scale at cutoff ≤96; 110 → 0.998, 120 → 0.929, 126+ → 0.866 (coverage values include 50/56/64/102/119/120/136/153/183/192/255) |
| 9 | 125 | 0.994 | 0.88 | 0.990 | 0.88 | good |
| 10 | 126 | 0.970 | 0.94 | 0.963 | 0.92 | good |
| **11** | **128** | **0.984** | 0.85 | 0.984 | 0.85 | good — body candidate |
| 12 | 115 | 0.884 | 1.15 | 0.776 | 0.83 | **avoid** |
| 13 | 126 | 0.986 | 1.06 | 0.982 | 1.05 | good |
| 14 | 126 | 0.961 | 0.96 | 0.960 | 0.96 | good |
| 15 | 120 | 0.986 | 1.04 | 0.986 | 1.01 | good |
| **16** | any | **1.000** | 1.00 | 1.000 | 1.00 | native |
| 17 | 128 | 0.990 | 0.96 | 0.990 | 0.96 | good |
| 18 | 101 | 0.972 | 1.06 | 0.923 | 0.95 | marginal |
| 19 | 128 | 0.985 | 0.95 | 0.985 | 0.95 | good |
| 20 | 121 | 0.901 | 1.03 | 0.876 | 0.85 | **avoid** |
| 21 | 128 | 0.983 | 1.07 | 0.983 | 1.07 | good |
| 22 | 128 | 0.972 | 0.95 | 0.972 | 0.95 | good |
| 23 | 128 | 0.990 | 1.04 | 0.990 | 1.04 | good |
| 24 | 128 | 0.947 | 0.98 | 0.947 | 0.98 | marginal |
| 32 | any | 1.000 | — | 1.000 | — | native |
| 33 | 128 | 0.995 | 0.97 | 0.995 | 0.97 | good |
| 48 | any | 1.000 | — | 1.000 | — | native |

What the pixels look like (render to a text grid — no image viewing was involved; `#` = ink,
shade = alpha decile; generated in `build/research/out/ascii_compact.txt`):

```
stbtt 11px grayscale AA:                         stbtt 11px cutoff 128 (1-bit):
| ...             .       ..  .  .  ..  ..   |   |                                            |
|#@@@.           :@.     #@@# @-:@.#@@##@@#  |   |@@@@             @      @@@@ @  @ @@@@@@@@  |
|@=..  ..  ...  .-@.     @=-@.@-:@.@=-@@=-#  |   |@                @      @  @ @  @ @  @@  @  |
|@--- *@@* @@@*+@@@.     @-:@.@-:@.#*+#@*-.  |   |@    @@@@ @@@@@@@@      @  @ @  @ @@@@@@    |
|@-@@.@+=@.:-=@@=-@.     @-:@.@%%@.%@@%@@@%  |   |@ @@ @@ @    @@  @      @  @ @@@@ @@@@@@@@  |
|@-:@.@-:@.+@@@@-:@.     @-:@..+*@.@-:@@-:@. |   |@  @ @  @ @@@@@  @      @  @  @@@ @  @@  @  |
|@-:@.@-:@.@+=@@-:@.     @-:@.  :@.@-:@@-:@. |   |@  @ @  @ @@ @@  @      @  @    @ @  @@  @  |
|#@@# #@@% #@@@#@@@.     #@@#   :@.#@@##@@#  |   |@@@@ @@@@ @@@@@@@@      @@@@    @ @@@@@@@@  |
|.--. .--. .---.---      .--.    - .--..--.  |   |                                            |
|                                            |   |                                            |
|                                            |   |                                            |
```

```
stbtt 16px native (pixel-perfect):                                   shipped font_6x11.fnt (BMFont, scale 1.0):
| @@@@@                   @@         @@@@  @@  @@  @@@@   @@@@   |   |@@@@              @    @@@@ @  @ @@@  @@@@ |
|@@@@@@                   @@        @@@@@@ @@  @@ @@@@@@ @@@@@@  |   |@@@@              @    @@@@ @  @ @@@@ @@@@ |
|@@                       @@        @@  @@ @@  @@ @@  @@ @@  @@  |   |@    @@@  @@@  @@@@    @  @ @  @ @  @ @    |
|@@      @@@@  @@@@@   @@@@@        @@  @@ @@  @@ @@  @@ @@      |   |@ @@ @@@@ @@@@ @@@@    @  @ @@@@ @@@@ @@@@ |
|@@ @@@ @@@@@@ @@@@@@ @@@@@@        @@  @@ @@  @@  @@@@  @@@@@   |   |@ @@ @  @  @@@ @  @    @  @ @@@@ @@@@ @@@@ |
|@@ @@@ @@  @@     @@ @@  @@        @@  @@ @@@@@@ @@@@@@ @@@@@@  |   |@  @ @  @ @@@@ @  @    @  @    @ @  @ @  @ |
|@@  @@ @@  @@  @@@@@ @@  @@        @@  @@  @@@@@ @@  @@ @@  @@  |   |@@@@ @@@@ @@@@ @@@@    @@@@    @ @@@@ @@@@ |
|@@  @@ @@  @@ @@@@@@ @@  @@        @@  @@     @@ @@  @@ @@  @@  |   |@@@  @@@@  @@@ @@@@    @@@     @ @@@  @@@  |
|@@  @@ @@  @@ @@  @@ @@  @@        @@  @@     @@ @@  @@ @@  @@  |   |                                           |
|@@@@@@ @@@@@@ @@@@@@ @@@@@@        @@@@@@     @@ @@@@@@ @@@@@@  |   |                                           |
| @@@@   @@@@   @@@@@  @@@@@         @@@@      @@  @@@@   @@@@   |   |                                           |
|                                                                |   |                                           |
```

Note the shipped 6x11 BMFont's `0`/`8`/`6`/`e` are all solid or double-thick where the
thresholded TTF has counters. That is §3.6.

### 3.4 FreeType, hinting and the autohinter: no native instructions to use; the autohinter is not a win at 11 px

Every FreeType run below is host FreeType 2.15.0, ASCII 32–126, `FT_Load_Glyph(...|FT_LOAD_RENDER)`
(`build/research/ft_exp.c`). At 11 px:

| FreeType mode (`FT_LOAD_*`) | solid % | exact 255 % | partial px | ink mass (lit px if 1-bit) | IoU vs ideal (≥128 / 1-bit) | note |
|---|---:|---:|---:|---:|---:|---|
| `DEFAULT` + `TARGET_NORMAL` (gray) — what LÖVE asks for | 40.94 | 40.09 | 1481 | 1475.8 | 0.795 | **glyph-identical to explicit autohint (95/95)** |
| `NO_HINTING` + `TARGET_NORMAL` (gray) | 32.18 | 29.08 | 1900 | 1562.8 | **1.000** | exact area coverage; halo remains |
| `FORCE_AUTOHINT` + `TARGET_NORMAL` (gray) | 40.94 | 40.09 | 1481 | 1475.8 | 0.795 | same as default |
| `FORCE_AUTOHINT` + `TARGET_LIGHT` (gray) | 39.97 | 38.27 | 1495 | 1505.4 | 0.864 | slightly crisper, still halo |
| same, stem darkening disabled | 39.97 | 38.27 | 1495 | 1505.4 | 0.864 | glyph-identical (default off anyway) |
| `DEFAULT` + `TARGET_MONO` (1-bit) | 100.00 | 100.00 | 0 | 1254 | **0.831** | equals autohint mono (95/95 glyphs) |
| `FORCE_AUTOHINT` + `TARGET_MONO` (1-bit) | 100.00 | 100.00 | 0 | 1254 | 0.831 | autohinter snaps stems to grid, distorts shapes |
| `NO_HINTING` + `TARGET_MONO` (1-bit) | 100.00 | 100.00 | 0 | 1320 | 0.931 | plain 50 % coverage scan conversion |
| `DEFAULT`+`TARGET_MONO`+`NO_AUTOHINT` | 100.00 | 100.00 | 0 | 1318 | 0.922 | native hints are a no-op |

What this says:

- **No native TrueType hinting exists in this font** (no `fpgm`/`prep`/`cvt `, §3.1). FreeType
  fills the gap with its autohinter: `DEFAULT` is glyph-for-glyph identical to
  `FORCE_AUTOHINT` at every size tested (95/95 glyphs, gray and mono). FreeType's own header
  notes that mono hinting expects TTFs to "contain hints for B/W rendering (which most fonts no
  longer provide)" and that otherwise "you get ugly results at smaller sizes"
  (`freetype.h:3568-3577`); that is the fallback this font triggers.
- **Hinting is not what makes 1-bit text good here**: at 11 px, FreeType mono-*nohint* tracks the
  design better (IoU 0.931) than autohinted mono (0.831); at 33 px it is 0.991 vs 0.857. The
  autohinter is tuned for hinted outlines of normal fonts, not a 64-unit pixel grid.
- **stb_truetype + cutoff 128 (0.984 at 11 px) beats every FreeType mono mode.** The one
  slightly higher score is FreeType gray-nohint thresholded at ≥128 (IoU 1.000): for exact-half
  pixels FreeType writes alpha 128 where stb_truetype writes 127 (at 11 px: 21 vs 32 pixels at
  those values), so the same ≥128 cutoff keeps 30 pixels stb_truetype drops and drops 2 it
  keeps. The glyph shapes are otherwise the same; adding libfreetype to the PSP build for that
  rounding difference is not justified.
- At 16 px **all** FreeType modes (gray, light, mono, autohint) collapse to IoU 1.000 and mass
  0.99: the outline is already on the pixel grid, so no hinting mode can improve it.
- Grayscale contrast / gamma / stem darkening do not remove the halo because the partial
  pixels are still there (39–41 % solid at best). Raising contrast to create more 255s is
  thresholding with extra steps.

### 3.5 How Balatro / LÖVE actually renders m6x11plus.ttf

Read from the unpacked game and LÖVE 11.4 source:

| Step | What happens | Evidence |
|---|---|---|
| Creation | `render_scale = TILESIZE*10 = 200`; `love.graphics.newFont(file, 200)` | `game.lua:958-962`, `globals.lua:207` |
| Hinting | `newFont(file, size)` (2 args) → `newTrueTypeRasterizer(size, HINTING_NORMAL)` | LÖVE `src/modules/font/wrap_Font.cpp:70,102-118` |
| FreeType | `FT_Set_Pixel_Sizes(face, 200, 200)`; `FT_Load_Glyph(..., FT_LOAD_DEFAULT \| FT_LOAD_TARGET_NORMAL)`; `FT_Glyph_To_Bitmap(..., FT_RENDER_MODE_NORMAL)` → 8-bit gray LA8 atlas | LÖVE `src/modules/font/freetype/TrueTypeRasterizer.cpp:55,84-114,198-212` |
| Metrics | advance `>>16` from 16.16; glyph `spacing = floor(advance + 0.5)` **integer**; quads extruded 1 px into atlas padding | `TrueTypeRasterizer.cpp:114`, `graphics/Font.cpp:268,286-289` |
| Filter | font takes `getDefaultFilter()`; Balatro calls `setDefaultFilter('nearest','nearest',1)` in `set_render_settings()` **before** `set_language()` creates the font (the 3rd arg is anisotropy, `wrap_Graphics.cpp:1850-1864`, not a mipmap filter) | LÖVE `wrap_Graphics.cpp:1105`, `graphics/Font.cpp:61`; `game.lua:168-169,983-985` |
| Mipmaps | **none**: Font ctor forces `filter.mipmap = FILTER_NONE` | LÖVE `graphics/Font.cpp:61` |
| Gamma | LÖVE 11.4 gamma-correct default is `false`; Balatro never calls `setGammaCorrect` (no `gamma` in `conf.lua`/`main.lua`/`game.lua`) | LÖVE `Graphics.cpp:45`; `conf.lua:13-33` |
| Draw scale | `scale = text_scale * FONTSCALE/TILESIZE = text_scale * 0.005` (atlas px), times `prep_draw`'s `TILESCALE*TILESIZE` | `engine/ui.lua:726-727`, `functions/misc_functions.lua:819-830` |
| Canvas | 960×544; `love.resize(960,544)` → `TILESCALE = 3.65 * 544/941.7 = 2.1085`, i.e. 42.17 px per tile | `conf.lua:31-33`, `main.lua:280-290`, `game.lua:1119-1123,1255` |

Effective em size at 960×544 = **42.17 × text_scale px**. What "scale 1.0" means there:

| Balatro `text_scale` | em px at 960×544 | equivalent to m6x11plus design size |
|---:|---:|---:|
| 0.25 | 10.5 | 0.66× native |
| 0.30 | 12.7 | 0.79× |
| 0.35 | 14.8 | 0.92× |
| 0.40 | 16.9 | 1.05× |
| 0.45 | 19.0 | 1.19× |
| 0.50 | 21.1 | 1.32× |
| 0.70 | 29.5 | 1.84× |
| **1.0** | **42.2** | **2.64× native** |

UI definitions use `scale =` 303 times; the top values are 0.5 (48), 0.4 (48), 0.35 (37),
0.3 (30), 0.45 (30), 0.8 (16), 0.25 (15), 0.55 (15), 0.7 (15), 1.0 (6); median 0.45. So
**typical Balatro text is 0.3–0.5 = 12.7–21 px em at 960×544, and "scale 1.0" is 42 px em —
not 16 px.** Balatro never rasterises the font at a small pixel size: it rasterises a 200 px
gray atlas with FreeType (autohinted only because the font carries no instructions) and
samples it **nearest, without mipmaps** at 0.21 × text_scale (0.05–0.21× for text_scale
0.25–1.0), with integer advances. The 480×272 PSP screen is exactly half of Balatro's
960×544 canvas; if its layout were halved, Balatro's typical text would land at ≈ 6–11 px em
on the PSP — the port's 11 px body size is at the top of that range.

Take-away: Balatro is not a template for crisp small-size rasterisation. Do not copy "rasterise
big, nearest-sample down"; do copy the integer-advance idea.

### 3.6 The shipped BMFonts are a degraded baseline — the TTF is more faithful than fontbm's 11 px atlas

Compared glyph-for-glyph against every candidate render of `m6x11plus.ttf` at the same nominal
size (best rigid shift within ±2 px, ASCII 33–126):

| shipped atlas | nearest TTF candidate (best of all) | mean best IoU | exact glyphs |
|---|---|---:|---:|
| `font_6x11.fnt` (11 px) | stbtt cutoff 96 / 128 | 0.787 / 0.692 | 10/94 / 2/94 |
| `font_22px.fnt` (22 px) | stbtt cutoff 96 / 128 | 0.747 / 0.702 | 0/94 / 0/94 |
| `font_33px.fnt` (33 px) | stbtt cutoff 96 / 128 | 0.584 / 0.566 | 0/94 / 0/94 |

No FreeType mode at those sizes does better (11 px: FT mono-nohint 0.670, mono-autohint 0.678,
gray-native 0.694; 33 px: 0.563–0.653). The `.fnt` headers say `face="m6x11"`, `smooth="1"
aa="1"` (`font_6x11.fnt:3-4`) while the PNG alpha is strictly 1-bit — these atlases were not
produced by the FreeType/stb_truetype paths measured here and are not faithful renders of the
TTF. Concretely, in `font_6x11.png`:

- `e` (`font_6x11.fnt:78`) is a 4×6 block with **no counter**: the top row sets the middle two
  pixels and rows 1–5 are solid `####`; the stbtt 11 px cutoff-128 `e` keeps a 1 px counter notch
  (IoU 0.984 across the ASCII set).
- `0` (`font_6x11.fnt:25`) is a 23 px 4×8 cell with a doubled top row (`#### / ####`) and a
  ragged bottom (`#### / ### `); stbtt 11 px cutoff 128 gives the clean 4×7 ring (18 px). `8`,
  `6`, `9` carry the same double-thick rows (digit chars `font_6x11.fnt:25-34`).
- `A` (`font_6x11.fnt:42`) is 4×8 with two doubled rows at the top and a doubled crossbar
  (`#### / #### / #  # / #### / #### / #  # / #  # / #  #`); the TTF gives a clean 4×7 `A`.

Combined with `graphics_text.inc:52-55` (`roundf(glyph_w * scale)` per glyph: a 1-bit cell is
resampled by nearest at fractional scale, so a 5 px-wide glyph at 0.7 becomes 4 px and a 6 px
glyph becomes 4 px, dropping inconsistent columns), the current small-text look has as much to
do with a poor 11 px atlas and fractional nearest scaling as with anything else.

The other two small BMFonts are cleaner: `font_5x7` (lineHeight 12, base 10, 3–5 px
proportional glyphs) has real counters at 1.0 scale; `font_atarismall` (lineHeight 7, base 6,
3 px glyphs) is a legible micro font only at 1.0. Both are already wired to
`FONT_ROLE_MED`/`FONT_ROLE_TINY` (`src/graphics.c:87,92`). Neither TTF is present in
`game.love` (only `m6x11plus.ttf`).

### 3.7 Layout fit on 480×272: 16 px body text does not fit; 11 px does

The sidebar is the tightest text surface: panel 100 px wide at x=4, bands 92 px
(`src/ui/sidebar.c:231-234`), element boxes stored in `s_sidebar_elements` (`sidebar.c:269-300`):
info-box text column 54 px, score labels 30 px, pills 37 px, buttons 32 px, name strip 88 px,
rows 8–10 px tall with a few 14–16 px rows.

Advance widths of m6x11plus.ttf (unrounded float advances, `px/1024` units per px), against
the sidebar box each string is drawn in, with the current sidebar font's width at 1.0 for
reference. (Most sidebar labels are `FONT_ROLE_TINY`/`MED`/`LARGE` today, not 6x11; the table
asks what it would cost to put these strings in m6x11plus at each candidate size.)

| label | box (px) | today @1.0 | 8 px | 11 px | 14 px | 16 px |
|---|---:|---:|---:|---:|---:|---:|
| "Options" | 32 | TINY 28.0 | 22.5 | **30.9** | 39.4 | **45.0** |
| "Run" | 32 | TINY 12.0 | 10.5 | **14.4** | 18.4 | 21.0 |
| "score" | 30 | TINY 20.0 | 17.5 | **24.1** | 30.6 | **35.0** |
| "Score at least" | 54 | TINY 56.0 | 47.0 | 64.6 | 82.2 | **94.0** |
| "The Goad" | 88 | MED 44.0 | 28.0 | **38.5** | 49.0 | 56.0 |
| "Small Blind" | 88 | MED 53.0 | 31.5 | **43.3** | 55.1 | 63.0 |
| "1,250" | 44 | 6x11 22.0 | 15.5 | **21.3** | 27.1 | 31.0 |
| "1/8" | 22 | LARGE 29.0 | 10.5 | 14.4 | 18.4 | **21.0** |

Line height is the second constraint: 16 px em = asc 12 + desc 4 = 16 px
(`build/proto-ttf-out/stats.txt`), against 8–10 px label rows (e.g. `sidebar.c:297-299`) and
the 11 px line height the 6x11 roles are laid out on (`font_6x11.fnt:4`). **16 px m6x11plus
overflows the sidebar boxes horizontally (×1.45 over 11 px: "Options" 45.0 in 32, "score"
35.0 in 30, "Score at least" 94.0 in 54) and almost every label row vertically.** 11 px
advances sit within ~5 % of the shipped `font_6x11` BMFont widths on the same strings
("Options" 30.9 vs the BMFont's 32.0, "The Goad" 38.5 vs 38.0, "1,250" 21.3 vs 22.0) and match
its metrics: asc 8.25, desc −2.75, line 11. 8 px advances are ~0.72× of 11 px. "Score at
least" exceeds its 54 px column even in TINY today (56.0), so some boxes already rely on
clipping/fit logic. The `1/8` ante numerator is the one place where 16 px (21.0 in a 22 px
field) is a better fit than today's 22 px LARGE BMFont (29.0) — but it is a single glyph run,
not a body-text case.

So 11 px is the layout-compatible body size (same line height, widths within ~5 % of the
font it would replace); 16 px is a heading size only unless the layout is re-authored; 32/48
px are native-scale display sizes.

### 3.8 SDF/MSDF, LCD subpixel AA, gamma-correct blending and stem darkening

- **SDF/MSDF** (Valve 2007; msdfgen): the technique encodes vector shapes in a distance field
  so a *low-resolution texture can be magnified* without losing sharpness; MSDF exists to
  recover sharp corners using all three colour channels (msdfgen README). The PSP target has
  no magnification problem: the text is drawn 1:1 at its target size, the font has no curves
  or composites to preserve, and whatever is drawn at 11 px is rendered once at 11 px. Runtime
  alpha shaping from a distance field is a shader technique (Valve: "with the use of
  programmable shading, the technique is extended…"), and the PSP GE is fixed-function
  (`docs/project/CONTEXT.md:23`) — no `fwidth`, no smoothstep pixel shader. Cost is higher too
  (distance-field generation, 3 channels for MSDF, prescale/range per atlas). **Not appropriate
  at 8–16 px here.**
- **Subpixel / LCD AA** (FreeType `FT_LOAD_TARGET_LCD`, a variant of `LIGHT` "optimized for
  horizontally decimated LCD displays", `freetype.h:3579-3581`): produces three coverage values
  per pixel to be applied to R, G and B separately. The GU blend in this project is a scalar
  alpha blend, `sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0)`
  (`src/graphics.c:1520`), with `GU_TFX_MODULATE` texture alpha (`graphics.c:919`); there is no
  per-channel alpha path, and the 480×272 panel (~128 ppi on a 4.3″ screen) does not need it.
  **Not applicable.**
- **Gamma-correct alpha blending / stem darkening**: PSP blending happens on 8-bit values
  straight into the framebuffer (same call, no sRGB/linear stage), and the GE has no shader to
  insert one. FreeType's own CHANGES for 2.6.2 say stem darkening is off by default precisely
  because "you need linear alpha blending and gamma correction to get correct rendering
  results… Applying stem darkening without proper gamma correction leads to far too dark
  rendering results". Our stem-darkening-off run produced bit-identical output to light
  hinting at 11 px. **Not a lever at this size on this hardware.**

## 4. Options comparison matrix

| Option | Crisp / halo | Readability 8–16 px (measured) | Memory / boot cost | Implementation complexity | Layout fit 480×272 | Verdict |
|---|---|---|---|---|---|---|
| 0. Today: BMFont `font_6x11` 1-bit, NEAREST, fractional `roundf(w*scale)` | hard pixels, no halo, but uneven dropped columns and degraded shapes (`e`/`0`/`8` counters lost) | mediocre; ≈ 0.70–0.79 IoU vs any m6x11plus render at 11 px | 16 KB RGBA atlas (64×64), already loaded | shipped | designed around it; widths match to ~5 % | replace for m6x11plus sizes |
| 1. Native grid 16/32/48 px, no AA (stbtt or FreeType) | **perfect**: 0 partial px at 16, 32, 48, 64; 16 px is the real design | 16 px: IoU 1.000, 9 px cap height, 6 px x-height — crisp and very readable; 12–15 px not available (non-native) | 32 KB per RGBA atlas at 16 px (prototype); 65 ms for 7 sizes total | trivial (same atlas code; no threshold needed) | **16 px overflows** sidebar boxes ×1.45 and 8–10 px rows (needs layout rework); 32/48 only for display/title | **use for display sizes and any re-authored 16 px body** |
| 2. stb_truetype coverage + 1-bit cutoff, NEAREST 1:1 | **perfect**: alpha 0/255 only, so 0 partial px by construction (confirmed by the NEAREST probe at 16 px) | 11 px cutoff 128: IoU 0.984 (mass 0.85); 14 px 128: 0.960; 8 px: IoU 1.000 only at cutoff ≤96, heavier (mass 1.16); 12 & 20 px bad (≤0.90 best) | same atlas sizes as option 1 (32 KB at 11 px RGBA; 336 KB for 7 sizes prototype; halves if `GU_PSM_4444`) | trivial: one compare per coverage byte in `build_face`, per-size atlas, `NEAREST` quads, integer dest rects | **11 px fits** existing layout (line height 11; widths ~5 % of 6x11) | **recommended default** |
| 3. Grayscale AA + gamma / contrast / stem darkening | still halo: FreeType gray-native 60 % partial, light 62 %, no-hint 71 % at 11 px | IoU ≥128: gray-native 0.795, light 0.864; no better than threshold once binarised; extra pixels just glow | same as 2 | gamma needs shader (absent); contrast = threshold; stem darkening needs linear blend + gamma and does nothing here (identical output) | 11 px fits | reject — best reproduced by 2 with less machinery |
| 4. FreeType hinted mono (autohinter / native) | 1-bit, no halo | 11 px: 1.000 solid but IoU 0.831 (autohint) / 0.931 (nohint); 16 px: 1.000; **no native TT instructions exist**, so only autohint is on offer and it distorts | needs libfreetype (size/perf unknown; not built here); and the repo's earlier intraFont integration was unreliable (`docs/font_test_research.md` §3.1) | high: new dependency, PSP build, cache | 11 px fits | reject for #2951; stbtt threshold wins on both fidelity and cost |
| 5. Dedicated small pixel fonts (`font_5x7` lineHeight 12, `font_atarismall` lineHeight 7, `font_3x6` broken) | 1-bit crisp at scale 1.0; 5x7 has clean counters; atari is 3 px wide, tiny | 5x7 fits a 12 px line; AtariSmall is a micro font for ≤7 px rows; both already used by TINY/MED roles | already in binary/archive, 0 extra cost | none (keep BMFont path, only at integer scale 1.0) | designed for these boxes | keep for <11 px labels; don't scale fractionally |
| 6. SDF / MSDF | resolution-independent shape, but smooth/grey edges by construction; needs shader for proper AA | worse at 8–16 px than direct 1-bit raster; no gain for a grid-aligned pixel font | 1–3 channels per px + generation; bigger atlases than 1-bit glyph rects | high (offline generator + runtime edge function); no programmable shader on PSP | no need | reject |
| 7. Subpixel / LCD AA | triples horizontal coverage; still grey | not usable: GU blends one scalar alpha; 128 ppi panel; unknown subpixel geometry | 3× coverage storage | high, no pipeline support | — | reject |

## 5. Recommendation for issue #2951

1. **Render m6x11plus.ttf as 1-bit atlases, one per exact integer pixel size, built at boot
   with stb_truetype + coverage cutoff, sampled `GU_NEAREST` at 1:1 texel mapping.** Threshold
   the coverage byte in the prototype's existing loop (`proto_main.c:243`):
   `alpha = (cov >= CUT) ? 255 : 0`. No grayscale AA, no gamma, no stem darkening, no hinting
   library.
2. **Sizes and cutoffs:**
   - **11 px, cutoff 128** — the default body/small size. It is the layout-compatible size
     (advances within ~5 % of today's 6x11 BMFont; line 11 = asc 8.25 + desc 2.75) and the best
     non-native size for this font (IoU 0.984, no empty glyphs). Use cutoff 96 only if a
     bolder look is explicitly wanted (mass 1.05, IoU 0.825 — expect fatter uneven edges).
   - **22 px and 33 px, cutoff 128** — keep `LARGE`/`TITLE` metrics unchanged (IoU 0.972 and
     0.995). If `TITLE` can move from 33 to 32 px, **32 px needs no threshold and is exact**;
     likewise **16 px** (exact) once a layout has room for it — but 16 px does not fit the
     current sidebar (§3.7).
   - **8 px only at cutoff ≤ 96 (use 96), for micro labels**; it is an exact half-scale
     (IoU 1.000, 16 % heavier than ideal) and heavier-looking than 11 px (cutoff 120 already
     drops to IoU 0.929, 126+ to 0.866). Prefer keeping `font_5x7`/`font_atarismall` at
     integer scale 1.0 for existing tiny roles.
   - **Do not render at 12 px or 20 px** (best achievable IoU 0.884 and 0.901).
3. **Draw path:** `GRAPHICS_TEXTURE_FILTER_NEAREST` for every glyph quad (never LINEAR on the
   1:1 atlas — see §3.2), integer destination rects, no `roundf(w*scale)` fractional scaling of
   glyph cells. Effects that scale or rotate letters (`pop_in`, `pulse`, `rotate`) should either
   snap to integer positions or be accepted as transient shimmer; test them.
4. **What to prototype next** (small, single-purpose, on top of the existing throwaway binary):
   - In `build_face`, add the cutoff (configurable per size); build atlases for `{8, 11, 16, 22,
     32, 33}` with cutoffs `{96, 128, any, 128, any, 128}`; switch `ttf_draw` to NEAREST.
   - Run the existing PPSSPP harness and assert on the framebuffer: partial-pixel count in the
     TTF text rows must be **0** (the NEAREST 16 px probe already gives 337 pure-white of 338
     lit), and compare boot time with the 65 ms / 336 KB 7-size baseline (`stats.txt`); if boot
     time matters, drop sizes not used (`11/22/33` alone = 32 + 64 + 128 = 224 KB of RGBA as
     measured by the prototype's atlas dimensions; test `GU_PSM_4444` to halve it if blanking
     looks right).
   - Compare the same strings at 11 px 1-bit against the shipped `font_6x11` strings and check
     the overflow checks (`sidebar_overflow()`, or the equivalent in whichever UI owns a label)
     for strings that get wider, e.g. "Reroll $5" 37.8 vs 36.0.
5. **Do not** add FreeType, SDF/MSDF, LCD AA or gamma blending for this ticket. If a future
   ticket wants reference-faithful "how Balatro does it", that is a separate decision (200 px
   nearest-sampled atlas, §3.5), and it is worse for small text than what is recommended here.

## 6. Open questions / what was not tested

- No PPSSPP run with thresholded 1-bit atlases yet — the recommendation's framebuffer claim
  (0 partial pixels) is inferred from the NEAREST probe at 16 px (which already produced 337
  pure-white of 338 lit) and from the host alpha histograms, not yet from an 11 px 1-bit binary.
- FreeType was run on the host only (2.15.0); no PSP FreeType build was attempted, so its
  runtime cost and integration risk are unmeasured (the repo's intraFont history is the
  warning, `docs/font_test_research.md` §3.1).
- "Readability" is proxied by IoU against the exact-area ideal, ink mass, counters and ASCII
  inspection; no human perceptual evaluation was run and no rendered image was viewed.
- Only ASCII 32–126 was measured (the 225-codepoint font also maps Latin Extended-A and
  U+03BC; U+2014, U+2026, U+2190, U+2192, U+203A are absent — verified via `cmap`). Non-ASCII
  glyphs are assumed to behave like ASCII at the same sizes; not measured.
- Kerning is absent from the font (no `kern`/`GPOS` tables); no kerning was applied anywhere.
- Layout fit was checked only on sidebar element boxes, not the full UI.
- The PPSSPP probe used the software renderer; hardware GE bilinear/nearest sampling behaviour
  was not measured. The LINEAR-at-1:1 blurring was observed on PPSSPP software only.
- Rotation/pop-in/bump text effects on 1-bit glyphs, and atlas memory formats other than
  `GU_PSM_8888` (prototype's 4 B/px), were not tested.
- 24/40/56 px and >64 px were not analysed in depth; 16/32/48/64 suffice for this question.

## See Also

- [`docs/design/font-hierarchy.md`](../design/font-hierarchy.md) — roles and text-size mapping the
  port ships today.
- [`docs/font_test_research.md`](../font_test_research.md) — earlier sidebar/intraFont findings.

Reproduction: throwaway hosts live in `build/research/` (`stbtt_exp.c`, `ft_exp.c`,
`analyze.py`, `bmfont_compare.py`, `out/*.txt`, `psp_probe/`). They are gitignored and can be
deleted.
