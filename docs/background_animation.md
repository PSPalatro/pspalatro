---
type: doc
status: done
area: graphics
tags: [animation, graphics]
---

# PSPalatro — Animated Background (Calm Plasma)

**Current** — The calm-plasma animated background.
> **Purpose:** Reference for the real-time animated background: what it is, how it
> works, and every tunable knob. **Read this before tuning.** Update it when a
> knob changes.
>
> **Where:** `src/draw_ui.c` — `game_draw_animated_background()` and helpers
> (`bg_swirl`); `src/bg_tune.c` — the per-state `BgTune` table (`g_bg_tunes`),
> `bg_tune_splash()` and `bg_tune_for_state()`, and the tune morph
> state machine (`bg_tune_set_target()` / `bg_tune_get_effective()`, boss
> `BOSS_TUNE`); `src/main.c` — the sweep harness (`BG_TUNE_SWEEP` +
> `RENDER_TEST` + `FRAMEBUFFER_DUMP`).
> **Callers:** splash and menu only (`draw_stage_background()` →
> `bg_tune_for_state()`). Blinds, in-game and shop draw the **baked felt paint
> texture** instead (`felt_paint.png`, drifted; #2688) — see §2.10. The felt
> never draws the swirl.
> **Replaces:** the old pre-baked 10-frame `anim_frames.bin` playback (5 MB RAM,
> 2 fps, loop seam). Now a live vertex-deformed mesh (~228 verts, 18×11 grid).

---

## 1. What it is

A faithful, real-time port of Balatro's `background.fs` domain-warp shader,
rendered the way the PSP can actually do it (no fragment shaders). The current
signature is the **calm plasma**: rotation off everywhere, slow authentic flow,
steady color crossfades between states.

- **One textured/untextured triangle grid** (24×14, GU_TRIANGLE_STRIP) covering
  the screen
- The shader's math is evaluated **per vertex** on the VFPU (`bg_swirl()`), then
  the GPU smooth-interpolates color across each cell
- Per-vertex color comes from the **same warp value** that drives the geometry →
  palette morphs with the swirl (the Lumines vertex-color trick)
- The grid is drawn **untextured** (pure color field) — the real shader has no
  texture; the tile we tried added per-cell noise (33k colors vs reference's 107)
- A **concentric-ring vignette** fakes the CRT post-pass edge feather

**Motion has two independent layers:**
1. **Vortex rotation** — the whole swirl field turns around screen center by
   **pre-rotating each vertex's evaluation point** about screen center before
   the warp (`tune.spin_speed` → `k.rot_angle`, `draw_ui.c:621`). Calm signature:
   `spin_speed` is **0.0 everywhere** (see 2.3 for the mechanism change).
2. **Domain-warp flow** — the 5-iteration feedback warp evolves over time
   (`time_sec * tune.flow_speed` inside the warp loop; this is the liquid shimmer)

Transitions between states are **calm color crossfades**: the old A2 field-slide
(up to 30px during fades) was deleted — it read as the background accelerating
on screen changes (see §3). The stage-UI pane slide (#1676) covers the switch;
the field stays steady.

---

## 2. All tunable knobs (in code order)

All vortex knobs live in the per-state `BgTune` table (`g_bg_tunes` in
`src/bg_tune.c`) and the boss `BOSS_TUNE` in `src/bg_tune.c` — the old
`BG_SPIN_AMOUNT` / `BG_SPIN_SPEED` `#define`s were removed; the tune is the
single source of truth. The `BgTune` struct carries the color stops, contrast,
and every motion knob — the draw function reads ONLY from the tune (no hardcoded
colors/speeds in the draw). Everything else is inline constants in
`src/draw_ui.c`.

### 2.0 Per-state tune table — `g_bg_tunes` + `bg_tune_splash()`/`bg_tune_for_state()`
```c
// BgTune: c1[3] c2[3] c3[3] contrast spin_amount spin_speed flow_speed
static const BgTune g_bg_tunes[6] = {                       // draw_ui.c:457
    [GAME_STAGE_MENU]      = { {0.550,0.200,0.160}, {0.200,0.320,0.500}, {0.030,0.040,0.050}, 2.0, 0.95, 0.0, 3.0, 0.10, 48, 28, 1, 0.12 },  // hard 48x28 flat (#2685)
    [GAME_STAGE_BLINDS]    = { {0.282,0.466,0.388}, {0.408,0.673,0.561}, {0.220,0.362,0.302}, 1.0, 0.65, 0.0, 2.0 },  // felt #50846e
    [GAME_STAGE_INGAME]    = { {0.282,0.466,0.388}, {0.408,0.673,0.561}, {0.220,0.362,0.302}, 1.0, 0.65, 0.0, 2.0 },
    [GAME_STAGE_SHOP]      = { {0.282,0.466,0.388}, {0.408,0.673,0.561}, {0.220,0.362,0.302}, 1.0, 0.65, 0.0, 2.0 },
    [GAME_STAGE_GAME_OVER] = { {0.282,0.466,0.388}, {0.408,0.673,0.561}, {0.220,0.362,0.302}, 1.0, 0.65, 0.3, 2.0 },  // (flat fill used; tune unused)
    [GAME_STAGE_YOU_WIN]   = { {0.282,0.466,0.388}, {0.408,0.673,0.561}, {0.220,0.362,0.302}, 1.0, 0.65, 0.3, 2.0 },
};
```
Calm signature: **spin_speed 0.0 on every active stage**, flow 2.0, contrast 1.0,
spin_amount 0.65. (The GAME_OVER / YOU_WIN rows still carry spin 0.3 but are
never used — those stages keep their flat colour fill.) `bg_tune_splash()`
returns the MENU entry (single source of truth for menu + splash — no duplicated
literals). `bg_tune_for_state()` (`draw_ui.c:474`) returns `g_bg_tunes[stage]`
— this computes the morph **target**; the draw consumes
`bg_tune_get_effective()`. Boss blinds (stage `BLINDS` + `run.blind ==
GAME_BLIND_BOSS`) override to `BOSS_TUNE` (`bg_tune.c:16`):
`{ {0.113,0.162,0.205}, {0.163,0.235,0.296}, {0.088,0.126,0.159} }`, contrast 2.0,
spin_amount 0.65, **spin_speed 0.0** (calmed), flow 2.5 — the boss reads
differently through **darker color + contrast**, not speed.

### 2.1 Grid resolution — `BG_GRID_COLS` / `BG_GRID_ROWS` (lines ~434-435)
```c
#define BG_GRID_COLS 18
#define BG_GRID_ROWS 11
```
| Value | Effect |
|-------|--------|
| 18×11 (current) | ~228 verts, ~2.2k VFPU trig calls/frame — perf profile #1 cheap-out (issue #1047): was 24×14 (~375 verts); facets invisible at both densities, field sampling loss verified via BG_TUNE_SWEEP before/after diff |
| 24×14 | previous default — ~375 verts, ~7.5k trig/frame (with 3-iter warp); known-good perf, kept in git history |
| 48×28 / 64×36 | finer warp detail, **6-16× CPU cost** — vision pass says grid facets are NOT visible at 24×14, so densifying buys nothing visible; do not raise without a perf measurement on an idle host |

### 2.2 Vortex strength — `tune.spin_amount` (per-state table)
Per-state values: `0.65f` everywhere (menu, stages, boss).
The **radial twist**: how much rotation depends on distance from center.
```
angle = atan2(y, x) + speed - 10.0 * (amount * len + (1 - amount))
```
| Value | Look |
|-------|------|
| 0.0 | uniform rotation — no vortex, gentle swirl (real game's rest state) |
| 0.65 (current) | calmer 2-arm dipole — vision-verified closest to reference |
| 1.0 | full spiral vortex (real game's boss-blind max) |
| 1.5–2.0 | aggressive tight spiral, deep cavern look |

Note: in the calm signature spin_amount only sculpts the *static* vortex shape —
it no longer contributes visible rotation (spin_speed is 0). Its color effect
now feeds the paint mix via `cm` (2.11), which is why the sweep's variant 09
probed 0.80.

### 2.3 Vortex rotation speed — `tune.spin_speed` (per-state table)
Per-state values: **0.0 everywhere** — menu/blinds/ingame/shop **and** boss
blind. (GAME_OVER / YOU_WIN rows read 0.3 but their tune is unused.) This is the
calm signature: no rotation, matching the reference bake, which never rotates
(§6).

**Mechanism (changed):** rotation is NOT a time term added to the polar sampling
angle anymore. Instead the draw pre-rotates each vertex's **evaluation point**
about screen center by `k.rot_angle = -time_sec * spin_speed`
(`draw_ui.c:621`), then runs `bg_swirl()` on the pre-rotated coords
(`draw_ui.c:639-647`). The warp executes in a rotated frame under a fixed vertex
grid, so the **whole pattern turns rigidly**. The old sampling-angle rotation
(`+ iTime * spin_speed` in the polar phase) was scrambled by the fixed-axis
5-iteration warp into incoherent shimmer — a verified dead end (§3).

At 0.0 the field has no rotation at all; the only motion is domain-warp flow
plus the B3 sine wander on color/flow (2.10). If you want visible rotation
again, this is the knob, but every calm-plasma variant vision-tested settled
on 0.0.

### 2.4 Flow speed — `tune.flow_speed` (per-state table, `bg_swirl()`)
```c
k.warp_speed = time_sec * flow_speed;   // draw_ui.c:614
```
Speed of the domain-warp evolution (the liquid shimmer). Was hardcoded 4.0 in
`bg_swirl`; now per-phase: **2.0 on menu/blinds/ingame/shop** (calm — matches
the real game's `time * 2.0`), **2.5 on boss blinds**. The old 4.0 was the
bake's 10-frame hack; 2.0 is the authentic slower flow.

Two modifiers stack on top:
- **Boss ramp** (`draw_ui.c:615-616`): during a boss blind
  `k.warp_speed += fminf(time_sec * 0.05f, 1.0f)` — effective flow drifts
  2.5 → 3.5 over the first ~20 s of the blind. A slow intensification, not a
  jump.
- **B3 wander** (`bg_tune.c:107`): `flow_speed *= 1.0f + 0.12f * sinf(secs*0.9f)`
  on the global clock — effective 2.0 wanders 1.76–2.24 continuously.

Measured note: flow_speed is the **weakest motion knob** (full range 1.0→3.0 is
only +6-15% frame-diff; judge it by animation, not stills — §6).

### 2.5 Warp magic constants (inline, `bg_swirl()` — DO NOT TOUCH)
```c
5.1123314, 0.353, 0.131121, 0.113, 0.711
```
Exact constants from the real `background.fs`. These define the warp character.
Changing them moves away from the reference — leave as-is unless deliberately
exploring.

### 2.6 Polar swirl phase — `k.rot_speed = -0.5*0.5*0.2 + 302.2` (line ~605)
```c
k.rot_speed = -0.5f * 0.5f * 0.2f + 302.2f;   // draw_ui.c:605 — CONSTANT, no time term
```
The `-0.5 * 0.5 * 0.2` term is the muted background rotation (SPIN_ROTATION ×
SPIN_EASE × 0.2); `302.2` is a static phase offset. **There is no
`iTime * spin_speed` term here anymore** — the visible-rotation term that used to
live in this expression moved to the pre-rotation `k.rot_angle` (2.3). The 302.2
constant matches the reference: `bake_frames.c` keeps the rot term constant
(`IS_ROTATE=false` — the reference never rotates, this is a home-grown addition).
Only the `-0.05` term is worth touching if you want a slightly different start
angle — minor.

### 2.7 Pixel quantization — `pixel_size = sl / 450.0f` (line ~604)
```c
float pixel_size = sl / 450.0f;   // sl = sqrt(480² + 272²)
```
Snaps the input coordinates to a locked pixel grid before warping (the real
shader's retro-chunky character). 450 = visible chunky blocks; 700 (real game)
= sub-2px at PSP res, effectively invisible. Lower number → chunkier.

### 2.8 Per-phase tune — `BgTune` (draw_api.h) — colors ARE the config
```c
typedef struct {
    float c1[3];          // RGB 0..1, rims (paint≈1)
    float c2[3];          // RGB 0..1, core bright (paint≈0)
    float c3[3];          // RGB 0..1, between
    float contrast;
    float spin_amount;
    float spin_speed;
    float flow_speed;
    float base_mix;       // flat c1 wash; 0 = 0.3 default, menu = 0.12
    int grid_cols;        // 0 = 18; menu = 48 for hard cell borders
    int grid_rows;        // 0 = 11; menu = 28
    int flat;             // menu = 1: GU_FLAT, one colour per cell
    float x_shift;        // menu = 0.12: removes the -0.12 offset (centred)
} BgTune;
```
The old `BgPalette` enum is gone — colors live in the tune itself, so the
draw function has no palette switch.

| Stop | Where |
|------|-------|
| SPLASH — muted red `{0.550,0.200,0.160}` / blue `{0.200,0.320,0.500}` / near-black `{0.030,0.040,0.050}`, contrast 2.0, base wash 0.10, 48×28 flat cells, centred (direct, NOT multipliers; #2685) | menu + splash |
| FELT — from `COLOR_FELT_STANDARD` (0xFF6E8450 = #50846e) via ×0.9/×1.3-cap-0.85/×0.7 → `{0.282,0.466,0.388}`/`{0.408,0.673,0.561}`/`{0.220,0.362,0.302}` | **dormant** since #2688: gameplay draws `felt_paint.png`; the tune remains the per-state table and the flat-fill fallback |
| BOSS — from `COLOR_FELT_BOSS` (0xFF3A2E20) via same rule → `{0.113,0.162,0.205}`/`{0.163,0.235,0.296}`/`{0.088,0.126,0.159}`, contrast 2 (literal lives in `bg_tune.c` BOSS_TUNE) | boss blinds |

### 2.9 Felt stop multipliers + bright clamp (rule the literals are derived from)
```c
c1 = base × 0.9        // rims, paint≈1
c2 = min(base × 1.3, 0.85f)   // core, paint≈0 — capped at 0.85 (~felt-mint)
c3 = base × 0.7        // between
```
- **×0.9 / ×1.3 / ×0.7** — the real game's tonal spread. Do NOT swap c1/c2
  (a past bug inverted the banding; bright core + dark rims is correct).
- **0.85 clamp** — prevents pure-white hotspots on bright bases. Raise toward
  1.0 for more pop, lower for flatter.
- The stops are baked as literals in `g_bg_tunes` (a static const table can't
  call a runtime helper); the derivation rule lives in this comment. The helper
  is still in `draw_ui.c` (not called at runtime) for verification.

### 2.10 Tune morph (B1) + always-alive wander (B3) — `src/bg_tune.c`
The old in-draw ease (one shared `bg_smoothstep` static, `g_bg_switch`
timestamp, multiple call sites, per-screen clocks — the splash-flicker bug) is
**gone**. Tune changes now run through the global anim pool:

```c
// bg_tune_set_target() — called ONLY from game_switch_stage game_state.c:665)
// and the boss-blind assignment site (input/input_game.c:430,442). Never from draw.
s_bg.current = bg_tune_settled();          // resume from settled value — mid-morph retargets never jump
s_bg.target = target;
s_bg.blend = 0.0f;
s_bg.track = anim_to(&s_bg.blend, 1.0f, BG_BLEND_SECS /* 0.8s */, EASE_OUT_CUBIC);
```
`bg_tune_settled()` (`bg_tune.c:70`) lerps **ALL** params between current and
target — c1/c2/c3 per channel, contrast, spin_amount, spin_speed, flow_speed —
and snaps current=target once the blend completes (≥0.999 or the track goes
idle), so menu→blinds→boss transitions have no rotation-speed or flow jump.
Longer = gentler cross-fade; shorter = harder cut.

Why the old flicker can't recur — the invariants:
- **I1 single owner:** ONE struct (`s_bg`), zero per-screen copies
- **I2 single advance:** the blend moves only via the anim pool
  (`anim_update(1/60)` in `game_draw`)
- **I3 single trigger:** targets set only from game_switch_stage + the boss
  assignment — draw code is read-only
- **Idempotent draw:** `game_draw_animated_background()` is a pure function of
  `(tune, time_sec)` — same state always draws the same frame (the old bug was
  one shared eased static + multiple call sites + per-screen clocks)

On top of the settled morph, `bg_tune_get_effective()` (`bg_tune.c:102`) applies
the **B3 sine wander** — a pure function of the global clock
`g_global_frame_ticks`, so identical game state still draws identical frames:
spin_speed ×(1 + 0.08·sin(0.7t)), flow_speed ×(1 + 0.12·sin(0.9t)), color stops
±0.02 at 0.5/0.6/0.4 Hz. At spin_speed 0.0 the spin wander is invisible; the
flow wander (1.76–2.24) and color wander are the only live motion besides the
warp itself.

### 2.11 Contrast — per tune (in the table)
```c
FELT/SPLASH: contrast = 1.0     BOSS: contrast = 2.0
```
Feeds the paint→color gain:
```c
k.cm = 0.25f * contrast + 0.5f * spin_amount + 1.2f;   // draw_ui.c:622 — FIXED
```
**History:** this was `0.5f * 0.15f` — a hardcoded literal shipped since the
first live-mesh commit (b60a23d) that silently froze spin_amount's color
contribution at 0.075. Now matches the reference formula
`cm = 0.25*CONTRAST + 0.5*SPIN_AMOUNT + 1.2`. Boss uses 2.0 for deeper, more
contrasted zones. Measured side-effect: contrast amplifies *perceived* motion
(steep edges) without moving the field (+3-5% displacement) — §6.

### 2.12 Vignette — `game_draw_animated_background()` (~line 648)
```c
const int rings = 5;
const float t = 8.0f;                 // ring thickness (px)
col alpha = 8 + i * 8                 // → max 40
```
Fakes the CRT edge feather. Current 5×8@40 is vision-tuned: max alpha 40 keeps
the edge darkening without a visible ring. History:
- 8×10@226 — near-black hole at r≈166 (BAD, fixed)
- 6×8@58 — dark ring gone, falloff still steep
- 5×8@40 (current) — mid-radius lifted, tail slope matches reference

---

## 3. What NOT to tune (verified dead ends)

| Idea | Why it failed |
|------|---------------|
| **Posterize vertex colors** (16 levels/channel) | Gouraud interpolation re-expands snapped vertex values per-pixel — can't reach the reference's ~107 colors. The reference's low color count comes from its 3-stop blend *clamping into flat zones*, not quantization. |
| **Mottle tile texture** | Pure color field is correct; the tile multiplied per-cell noise (33k colors vs ref's 107) — it adds noise, not value. |
| **Denser grid** (64×36) | 6-16× CPU cost; vision confirmed NO visible grid facets at 24×14. |
| **Bright clamp at 1.0** | Pure-white hotspots; 0.85 matches the felt-mint reference. |
| **Rotate the sampling angle** (`iTime * spin_speed` added to the polar phase) | The fixed-axis 5-iteration warp re-anchors the pattern, so rotating the warp *input* does NOT rotate the warp *output* — it scatters into incoherent shimmer. Vision: 0° (no rotation) gave the best-NCC match for every variant. Replacement (current): pre-rotate the evaluation domain about screen center (2.3) — polar-unwrap verified: variant 04 @ spin 0.8 measured −46° vs 45.8° predicted. |
| **A2 transition drift** (slide the whole field up to 30px, sin(alpha·π), during fades) | Deleted outright. The whole-field slide read as the background accelerating sideways on every screen change ("it speeds up"); the stage-UI pane slide (#1676) already covers the switch. Transitions are now calm color crossfades and the field stays steady. |

---

## 4. Known structural differences from the reference (by design)

- **Color count** ~29k vs reference's 107 — continuous per-pixel interpolation vs
  the shader's banded 3-stop blend. Not fixable at vertex level.
- **Radial contrast** Δ~27 vs reference's Δ~19 — the vortex's bright core and
  saturated mid-radius vs the calm green felt. Vision: structural, not
  vignette-tunable.
- **Felt base color** — `COLOR_FELT_STANDARD` is now **0xFF6E8450** (bright felt
  #50846e, matching the real game). History: it was 0xFF1B5E20, too dark to
  read on screen. Boss uses `COLOR_FELT_BOSS` 0xFF3A2E20.
- **Rotation** — the reference bake never rotates (`IS_ROTATE=false`, rot term
  constant); the PSP port's rotation is a home-grown addition. Calm signature
  (spin 0.0) matches reference behavior exactly.

---

## 5. Tuning workflow (use the harness)

Every tuning change ships with a before/after image:

```bash
# 1. Change a knob in src/draw_ui.c (table/constants) or src/bg_tune.c (BOSS_TUNE)
# 2. Normal build to the isolated test dir (NEVER bare `make`):
make deploy PSP_DIR="$HOME/.config/ppsspp/PSP/GAME/PSPalatroBGTest"
# 3. Single deterministic frame dump (RENDER_TEST, auto-exits after 200 frames):
make clean && make RENDER_TEST=1 FRAMEBUFFER_DUMP=1 deploy PSP_DIR="$HOME/.config/ppsspp/PSP/GAME/PSPalatroBGTest"
#    (run in PPSSPP; dump lands at frame 120 →
#     ~/.config/ppsspp/PSP/GAME/PSPalatroBGTest/frame_base.raw)
# 4. Parameter sweep — compare N variants side-by-side at FIXED times:
make clean && make RENDER_TEST=1 FRAMEBUFFER_DUMP=1 BG_TUNE_SWEEP=1 deploy PSP_DIR="$HOME/.config/ppsspp/PSP/GAME/PSPalatroBGTest"
#    renders the 12-variant g_sweep_tunes table × 3 times (t = 1.0/1.5/2.0 s),
#    dumps sweep_%02d.raw (one per frame) to the test dir, then auto-exits
#    (~36 frames). Variant table = calm set: rotation 0.0→0.3 probes, flow
#    2.0→4.0, one contrast 1.2 probe (08), one spin_amount 0.80 probe (09),
#    two control dups (07/10). EDIT the table in src/main.c to sweep your knob.
#    Pad-frame between dumps: sceGuSwapBuffers returns the buffer that was just
#    presented, so an immediate dump reads the PREVIOUS frame — one extra swap
#    before each dump (main.c) makes the dump read the frame just drawn.
# 5. ALWAYS redeploy a normal build when done — AND `make clean` between flag
#    sets (see Warnings — this has bitten us):
make clean && make deploy PSP_DIR="$HOME/.config/ppsspp/PSP/GAME/PSPalatroBGTest"
# 6. Convert raw → PNG, compare against the per-pixel reference
#    (bg_ref_t0/t12.png, generated from scripts/bake_frames.c's effect()).
```

**Warnings:**
- **CRITICAL — `make` does NOT rebuild when CFLAGS change**, only when sources
  change. After any sweep/capture build (RENDER_TEST / BG_TUNE_SWEEP /
  FRAMEBUFFER_DUMP flags), a plain `make deploy` silently deploys the
  **STILL-SWEEP build** — which auto-exits after ~36 frames ≈ looks like a
  crash right after boot (that was a real "crash" report once). **Always
  `make clean` between flag-set changes.**
- `make` (bare) deploys to the MAIN game dir (`GAME/PSPalatro`) — always use
  `make deploy PSP_DIR=...BGTest` for test builds.
- RENDER_TEST auto-exits after 200 frames; BG_TUNE_SWEEP after ~36 frames — a
  leftover capture build looks like a crash either way. Redeploy normal after.
- Perf comparisons must run under equal host load; this machine's concurrent
  sessions pin PPSSPP to ~8 fps regardless of the mesh (known-good: the mesh
  costs ~0.1 ms/frame; grid changes are the only real CPU lever).

---

## 6. Measured tuning findings (calm-plasma data, vision-verified)

Hard numbers from the sweep + frame-diff analysis, so nobody re-tunes blind:

- **flow_speed is the WEAKEST motion knob** — the full 1.0→3.0 range moves the
  frame-diff metric only +6-15%. You cannot judge flow from a still; it must be
  watched in motion. 2.0 was picked to match the real game's `time * 2.0`, not
  because it reads strongly.
- **contrast amplifies PERCEIVED motion without moving the field** — higher
  contrast steepens the color edges, so the same warp displacement reads louder
  (+3-5% displacement metric). It's a motion *loudness* knob, not a motion knob.
- **The felt family (sweep variants 00-09) is a tight cluster** — color stops
  are the only big look lever (Δ22-30 luminance units between variants),
  spin_amount is moderate (~5), and the motion knobs (spin/flow) are the
  smallest levers. To change the felt look, change the stops.
- **The reference bake NEVER rotates** (`IS_ROTATE=false`, rot term constant in
  `bake_frames.c`) — rotation is a home-grown addition, and calm (spin 0.0)
  matches reference behavior. Any visible rotation we ship is beyond the
  reference by construction.

### 2.10 Gameplay felt and splash backdrop are baked textures (#2688)

Both backgrounds are now textures generated offline and moved by UVs; the
per-vertex colour field below survives only as a fallback.


The gameplay felt (blinds, in-game, shop) is **not** this shader. It is one
512×256 texture, `assets/originals/felt_paint.png`, generated by
`tools/gen_felt_texture.py` and drawn through a 24×14 UV-warped mesh: the mesh
carries only texture coordinates, so the per-pixel detail survives while the
paint flows and travels (`FELT_FLOW_AMP` / `FELT_FLOW_SPD`, plus a 16 px/s
drift). A rigid pan of the tile was rejected in review — it reads as a sliding
image, not as movement.

- The reference shader is per-pixel. The PSP has no fragment stage and the
  18×11 vertex grid averaged its structure away, which is why every per-vertex
  felt attempt read as mud. Baking evaluates it at full resolution once.
- The baked field uses the palette fitted to Balatro's own green preview
  (`#4e7e64` / `#43c090` / `#509f7a`, contrast 1.3) with the **polar spiral term
  removed**, so the felt has no centre.
- The tile is made seamless on **both** axes by a half-size shift under a sine
  mask: the GE offers only `GU_REPEAT`/`GU_CLAMP`, and the flow warp can push a
  sample outside the tile on either axis.
- Stored 32-bit: the palette is narrow (red spans 13 levels) and 16-bit 4444
  flattens the texture to ~7 colours. 512×256×4 = 512 KB in main RAM.
- The boss blind keeps the flat `COLOR_FELT_BOSS` fill; the reference swaps the
  whole background palette for a boss, which one baked texture cannot do.

**Splash backdrop** (`splash_square.t8`, 512×512, 257 KB). `splash.fs` swirls
about the centre with an angle that grows with radius and a spiral that tightens
over time. The backdrop is baked **once** with that spiral (k = 3.4) and drawn as
a **single rotated quad**; the animation is a rigid rotation.

That construction was not the first choice, and the reason is worth keeping.

- A **polar** tile (u = angle, v = radius) with a ring/spoke mesh reproduced the
  motion correctly but banded: the GE interpolates UVs **linearly per triangle**,
  and `atan2`/`hypot` are not linear, so every cell carried a small
  discontinuity at its boundary. The result was one visible ring per mesh ring.
  Raising the ring count made them finer, never absent.
- Every other explanation was eliminated **on hardware**, in this order: T8/CLUT
  palettisation (rings persisted at 8888), palette quantisation (dithering
  changed nothing), the mesh geometry itself (a flat untextured disc was clean),
  the radial gradient stored in texels (`v` pinned to one row still banded), and
  the radial term in `u` (baking the spiral into the tile still banded). What was
  left was the curvature of the mapping itself, which no UV-side change removes.
- Rotating a **square** makes the mapping affine (`centre + R(θ)·(x, y)`), so the
  GE's interpolation is exact and there are no cell boundaries. Baked at 0.88
  scale so the screen's 276 px corner radius stays inside the texture's 256 px
  inscribed radius through a full turn; the cost is a 1.14× upscale.
- The trade: the winding is baked at k = 3.4 instead of animating 2.2 → 4.6,
  because a changing winding needs `u` to vary with radius, which is exactly the
  term that cannot be interpolated cleanly.

- Cards (`Game:splash_screen`'s 200-card vortex) are not implemented yet.

## See Also

- [[docs/card_rendering|Card Rendering]]
- [[docs/design/visual-style-guide|Visual Style Guide]]
- [[docs/architecture/game-systems|Game Systems]]
