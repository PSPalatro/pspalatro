---
type: doc
status: in_progress
area: project
tags: [sidebar, layout, migration, architecture]
---

# Sidebar Layout Migration Plan

**Current** — in_progress (#1494, slice of #1332).

**Purpose:** Plan for migrating sidebar from hand-written positions to container-based layout (#1494, slice of #1332).
**Wireframe:** `docs/architecture/sidebar_migration_wireframe.png` — zone containers on real geometry (left) + proposed build-time tree (right).

## Current state

The sidebar (`src/ui/sidebar.c`, 1186 lines) uses 109 position literals across the build and update paths. The layout works correctly — golden tests pass with 0 pixels difference.

### What works
- 118px sidebar with 4px margins
- Score value, chips/mult pills, tiles, buttons all positioned correctly
- 4x-scaled PNGs (score_value_box, block_chips, block_mult, separator) downscaled by GPU
- 1x PNGs (btn_*, tile_*) at native size
- All golden tests pass (ingame, shop, blinds)

### What doesn't scale
- 109 hand-written position literals, ~28 of them stamped per frame by the update walk (`sidebar.c:466-625`, the "baked position override" block)
- The stamp exists only because the root is a flat `ui_zstack` that gives every child the same origin (`sidebar.c:635`)
- Adding new widgets requires manual coordinate calculation

## Feasibility review (2026-09-22)

**Verdict: expressible with containers — verified, not assumed.**

Three findings that make this easier than it looks:

1. **`ui_layout` has the vocabulary**: hbox/vbox/zstack/grid, `margin[4]`, `gap`,
   `min_w/min_h`, `max_*`, `halign`/`valign`, and out-of-flow `off_x/off_y`
   (`ui.c:367-510`, `layout_vbox`).
2. **Every runtime conditional resolves at build time.** The stamp's two
   conditionals are `in_run` (stage is INGAME) and `debuff_block` (boss blind's
   `loc_debuff_lines`). Each screen builds its own tree (`blinds.c:398`,
   `ingame.c:92`, `shop.c:988`, `ui_cashout.c:279`) after the blind is known —
   both are knowable when `ui_build_sidebar` runs. No per-frame state drives
   position.
3. **The debuff collapse is a visibility flow.** `debuff_block` shifts 5 rects
   by 8px (`ud 4/24/25/26`). `layout_vbox` skips `!visible` children
   (`ui.c:212`, `:262`) — hiding the debuff labels in the header vbox
   reproduces the reference's collapse-and-recentre natively, deleting the
   ternaries instead of porting them.

**Already-proven convention:** overlay spacers 502–524 declare geometry via
`off_x/off_y` relative to the container origin (x=4) — comments literally say
"#1332/#1494: declared instead of restored every frame". The migration extends
this working pattern to the content nodes.

## Target structure

```
sb   zstack 118x272            baked texture host, origin x=4
├─ header    vbox  @0,8         ── ZONE 1 ──
│  ├─ debuffs vbox [visible <-> boss blind]   4 ternaries DELETED
│  ├─ name    label
│  └─ row     hbox
│     ├─ badge   image 34x34
│     └─ col     vbox
│        ├─ at-least label      (text col x=46, w=72)
│        ├─ target   label
│        └─ reward   label
├─ score     hbox  @0,80        ── ZONE 2 ──
│   [ "Round score" | spacer-expand | glyph 8x8 | value 24px ]
├─ pills     zstack @0,100      ── ZONE 3 ──
│  ├─ separator  @54,0  10x60
│  └─ row      hbox  @4,28
│     [ chips-cell 44x30 | X | mult-cell 44x30 ]
├─ xMult     label  @0,164
├─ lower     hbox  @0,168       ── ZONE 4 ──
│  ├─ nav    vbox
│  │   [ RunInfo 36x38 | Options 36x38 ]
│  └─ tiles  vbox
│     ├─ hbox [ hands 36x24 | discards 36x24 ]
│     ├─ wallet 77x24
│     └─ hbox [ ante 36x24 | round 36x24 ]
├─ hand-lvl  label  @0,248
└─ spacers   502..524  declared off_x/off_y  (unchanged)
```

## Execution order (zone by zone, golden gate each step)

1. **Zone 1 header** — carries all conditional logic (the 6 ternaries become
   visibility flow). Hardest first so a break bisects immediately.
2. **Zone 2 score row** — trivial hbox, 3 nodes.
3. **Zone 3 pills** — separator stays out-of-flow `off_x/off_y`, cells are hboxes.
4. **Zone 4 lower grid** — static, pure declaration; sub-containers `nav` vbox +
   `tiles` vbox.
5. **Delete the stamp block** (`sidebar.c:466-625`) once no userdata case
   writes position; update walk keeps text/visibility/texture writes only.

**Gate after each zone:** `make golden-test GOLDEN_SCREENS=ingame:2`,
`shop:3`, `blinds:1` byte-exact (0 px diff). The baked blit and
`g_sidebar_bg[]` overlay table read node rects, so they follow layout for free.

## What changes / what doesn't

| | |
|---|---|
| update walk `sidebar.c:466-625` | DELETED (28 per-frame stamps) |
| 6 ternaries `in_run`/`debuff_block` | → visibility flow in header vbox |
| `ui_build_sidebar` | +zone containers, children nested by zone |
| `g_sidebar_bg[]` / baked blit | unchanged (both read node rects) |
| Rendered pixels | **zero change** — goldens byte-exact is the proof |

## Risks

1. **Byte-exact goldens** — any margin arithmetic error fails the gate; that is
   the intended witness (issue: "if not expressible, that is #1332's
   deletion-adjacent evidence").
2. **`ui_zstack` does not skip invisible children** (`ui.c:459`, deliberate
   #1332 behaviour) — hidden header nodes must live in a vbox, not as zstack
   children.
3. **4x-scaled textures** — container sizes are screen-space; texture extents
   stay in `g_sidebar_bg[]` (`tex_w/tex_h`), single-tile since #1770.
4. **Scope** — one file (`src/ui/sidebar.c`), ~200 lines touched; verification
   is the long pole, not the edit.

## Recommendation

**Proceed**, zone by zone, gated byte-exact. The payoff is developer-facing:
deletes the stamp and the ternaries rather than translating them, makes spec
§2↔code traceability structural instead of comment-based, and makes the next
sidebar rect change safe (hand-positioned rects already caused rework —
#1775 needed two attempts). Ceiling: zero player-visible change; if the
sidebar is otherwise frozen, deferring costs nothing — but the migration is
self-contained and reduces code, so it is worth landing while sidebar work is
still active.
