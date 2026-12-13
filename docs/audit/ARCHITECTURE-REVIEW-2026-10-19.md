---
tags: [audit, architecture, sidebar, animation]
---

# Architecture review — 2026-10-19

Three architecture reviews run on the same day, all from a user-named pain point rather than a
codebase-wide scan: the **in-game sidebar**, **card movement**, and the **baked imagery pipeline**.
Each produced a ranked set of deepening candidates, one chosen route, and — for the first two — a
spec. This record exists so the rejected candidates survive: the specs carry the route, not the
reasons the other routes were dropped.

Method: the `improve-codebase-architecture` skill over the `codebase-design` vocabulary (module,
interface, depth, seam, adapter, leverage, locality) and the `GLOSSARY.md` domain terms, checked
against ADR-0001..0004. Evidence is code reading plus the committed golden pixels; no build or
emulator run was made for the analysis itself.

---

## 1. The in-game sidebar

### Module map

The sidebar is **four rebuilt copies plus one borrowed one**, not one module that persists.

| Module | Where | Interface |
|---|---|---|
| Builder `ui_build_sidebar` | `src/ui/sidebar.c` | `(parent, SidebarSpec)` → appends ~31 nodes; never positions its own root |
| Update walk `ui_update_sidebar_data` | `src/ui/sidebar.c` | `(root)` → DFS, then a `userdata` switch that writes text, visibility **and** geometry |
| Zone rect tables | `src/ui/sidebar.c` | one rect per positioned node, carrying **two coordinate systems** |
| Art table `g_sidebar_bg[]` | `src/ui/sidebar.c` | 11 rows; array order is draw order |
| Chrome draw | `src/ui/sidebar.c` / `src/draw_gameplay.c` | direct quads keyed by node rect, stage-gated |
| Hosts | `blinds.c`, `ingame.c`, `shop.c`, `ui_cashout.c` | each rebuilds the whole sidebar; the frame is established differently in each |

### The mechanism

Presence, brightness and origin are each owned by something different:

- **Brightness** — the art is drawn *before* the host tree, the values *inside* it. Any in-tree dim
  lands between them. Measured in the committed goldens, the same sidebar pixel: bright on shop,
  ~55% on booster, ~40% on cashout, while the value text beside it is identical on all three.
- **Origin** — the builder never sets its root's rect; the zone table bakes in
  `off_x = absolute − 4`. Cashout lays out at 0 and patches its root to 4 afterwards with no
  re-layout, so every widget sits 4px left of its panel and of its own value.
- **Presence** — six different expressions of "which phase", which disagree; pausing from in-game
  hides the sidebar, pausing from shop keeps it.
- One rect, two declarations, no enforced relation; "one owner per chrome pixel" (#2311) is true for
  the sign and false for the panel as a region.

### Candidates

| id | candidate | verdict | why |
|---|---|---|---|
| C1 | One owner of the frame | **taken** | The 4px shift is proven in the golden; deletes the `off_x` convention and two post-layout height caps |
| C2 | One paint owner for the region | **taken** (top) | The only candidate that touches "doesn't persist"; repairs three phases at once |
| C3 | One phase input | **taken** | Five write-only spec fields; presence differs by entry path |
| C4 | Top band as one slot | **rejected for now** | Three implementations for one slot, but it is content selection, not ownership — a follow-up, not a dependency |
| C5 | One declaration per element | **rejected for now** | The structural prize, but the largest; must follow the ownership changes rather than lead them |

Also rejected: any visual redesign, and the blind target/reward duplication between the sidebar and
the blinds screen (that is game-rule sharing, not chrome ownership).

**Route:** spec #2463, tickets #2466 (frame, merged as #2476), #2467 (paint), #2468 (phase),
#2470 (animation). #2469 (shop container) dissolved on contact with #2466 — the shop's VBOX *was*
the height inflater.

---

## 2. Card movement

### Module map

| Module | Where | Interface |
|---|---|---|
| Sequence engine | `auto_event_macros.h`, `automated_events.c` | a stage counter, 20 params, a 20-deep stack |
| Score sequence | `events_score.c` | the order of a scored hand |
| Action sequences | `events_actions*.c` | one sequence per player action |
| Animation event queue | `entity_event.c` | 12 event types, each init + per-frame func + duration |
| Motion integrators | `move_math`, `ui_spring`, `anim_track`, `idle_motion`, `juice_math` | **four time bases, two spring integrators** |
| Layout | `game.c`, `screen/ingame.c` | where a card should be — written directly into `DrawObject` |
| Draw-time composition | `card_render_atlas.c`, `screen/ingame.c` | the transform actually painted |

### The mechanism — five couplings, one record

Eleven mechanisms write the same `DrawObject`. Which one wins depends on where in the frame the
write happens, not on a stated owner.

1. **The renderer is a writer.** `game_draw_ingame_hand` recomputes the layout and resets
   `scale`/`angle` for every hand card, every frame. The deal's flip pinch, the discard's shrink and
   the tarot pop are overwritten before they are painted. **The tests pass because they never call
   the draw** — this is the "looks right in the test, wrong on the PSP" class.
2. **Two hand layouts** — a linear spread and a documented clamped fan; the draw uses the second,
   a render preset and a test believe the first.
3. **Absolute writes** — pop/flip/dissolve set `scale`/`angle` outright and restore identity,
   erasing the scored row's fan angle. The juice channel already does this correctly (composed at
   draw, documented as not clobbering `draw->scale`), so the fixed and broken patterns coexist.
4. **Three clocks, no arbiter** — stage waits of 10–30 frames gate a spring needing ~60; half the
   waits scale with game speed and half do not, and the spring never does.
5. **One boolean, three meanings** — `selected` means player picked it, in the poker hand, and
   this row gets the fan angle.

Measured consequence: the deal flip produced `pinch frames = 0, sweep frames = 0, min_scale = 1.000`
on every frame — motion without animation.

### Candidates

| id | candidate | verdict | why |
|---|---|---|---|
| A | One owner for the fan and hand targets | **taken** (top) | The renderer-as-writer mechanism; un-clobbers flip, dissolve and tarot pop |
| B | Compose transforms, never write an absolute | **taken** | Restores the scored-row fan; the juice channel is the existence proof |
| C | One clock per sequence | **rejected for now** | Ends the tuning loop, but depends on A+B owning the motion first |
| D | A sequence the caller owns, not a global stack | **rejected for now** | Would make sequences drivable in a host test without a singleton — a separate ownership change |
| E | One model for the scoring numbers | **rejected for now** | Genuinely dead (write-only mirror, unread floater geometry), but independent and cheap; do it whenever |

Also rejected: the full scoring choreography (not re-litigated), and event-queue internals.

**Route:** spec #2472, tickets #2473 (fan + sequence seam, merged to `integ/card-transform` as
#2478), #2474 (compose motions), #2475 (one clock).

---

## 3. Baked imagery and silhouettes

### Module map

**Making:** `tools/generate_ui_assets.py` (15 UI PNGs, sizes as local literals echoed into filenames), `tools/build_textures.py` (manifest line → carray; pads to pow2), `assets/manifest.json` (37 entries: name, src, role, format, max_dim, atlas), `src/graphics_procedural.c` (5 boot textures), `src/draw_core.c` (creates them unconditionally).

**Using:** `src/graphics.c` (quad + bind + 9-slice + outline; six loose floats, UV in texels, filter an argument at every bind), `src/ui/ui.c` (node draw; reads `corner_r`, `texture`, `uv[]`), `src/ui/ui_common.c` (rect → 9-slice or 7 quads), the art tables in `src/ui/sidebar.c` and `src/screen/shop.c`, `src/card_render_atlas.c`.

### The mechanism

**There is a manifest for provenance and no record for geometry.** Every visual object is re-described as literal numbers at each hop, and nothing compares the descriptions. Quality is whatever the last literal said. The tell is the asymmetry: **colour** has one owner, a traceability page and a quantisation rule; **geometry** has none.

Measured instances:

- `sidebar_bg` is baked at 126, drawn into a 118-wide node with a 126-texel UV, and its fallback path samples 118 — one texture, three sizes, no comparison.
- The shop's destination *is* the texture size, so layout cannot size it.
- `node->corner_r` is written as 1.5, 4, 5 and 6 across 20+ nodes and read only on a branch that never executes; every 9-slice passes `border=4`. **A 1.5px badge and a 6px modal both render at 4**, while the component audit certifies "corner 6".
- Two rounded-rect textures are generated with byte-identical pixels, chosen between by a comment that is wrong about one being 40% alpha.
- Four panels are baked as 4×4 grids of identical cells while every consumer samples cell (0,0): ~205 KB of `.rodata` for ~13 KB of used pixels.
- Four textures are loaded and drawn nowhere; the reachability check counts a load-list name as reachable.

### Candidates

| id | candidate | verdict | why |
|---|---|---|---|
| D1 | One geometry record per visual object | **recommended first** | The record already crosses the seams but carries no geometry; fix it and "authored ≠ drawn" becomes checkable instead of a silent resample |
| D2 | One owner of a silhouette | **recommended second** | The radius is the most visible defect (1.5 and 6 both render at 4); the second half of the same ownership problem. Costs goldens on 27 screens |
| D3 | One bake, one output record | **deferred** | ~192 KB `.rodata` recovered and 4 packing loops deleted, but independent and lower value |
| D4 | A drawn-object seam a host test can see | **land with D1 or D2** | It is what makes either claim provable without a runtime; host-only cost |
| D5 | Extend "one owner per" to silhouettes | **deferred** | Small, follows D2; extends `docs/render-ownership.md` rather than reversing it |

Out of scope: any change to the colour system (it is the working counter-example), and the four loaded-but-undrawn textures (they need a decision about whether a screen was planned, not an architecture change).

**Route:** none yet — this review has findings, not a spec. Charting it is the open decision.

---

## What this record is for

The route each spec takes is in the tracker. What is here, and only here, is **why the other routes
were dropped**. A future review that re-suggests collapsing the top band, or one-declaration-per-
element, or a sequence-as-value, should read the verdict table first: each was considered, ranked,
and deliberately sequenced behind something else — not missed.

Two findings are worth carrying forward independently of either review:

- **The renderer is a writer** is a general hazard in this codebase, not a card-specific one. Any
  screen whose draw both computes layout and paints it has the same defect class.
- **The goldens were drifting invisibly** while the gate stayed green (`booster:9` failed
  identically before and after; three screens 14 commits stale). Filed as #2480.

## See Also

- [Sidebar spec #2463](https://github.com/scotthawes/PSP-latro/issues/2463)
- [Card movement spec #2472](https://github.com/scotthawes/PSP-latro/issues/2472)
- [[docs/design/specs/sidebar|Sidebar spec (document)]]
- [[docs/design/specs/ingame|In-Game Playfield]]
- [[docs/design/animation-timing|Animation Timing]]
- [[docs/README|Documentation Map]]
