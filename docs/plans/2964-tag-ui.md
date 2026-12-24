---
type: doc
status: done
area: project
tags: [tags, ui, plan]
---

# Plan: #2964 — tag UI icons, duplicate draw and descriptions

**Current** — implemented for #2964; once landed it is the record of the decision.
**Issue:** [#2964](https://github.com/scotthawes/PSP-latro/issues/2964)

## Goal

Fix the tag UI defects found while play-testing #2960:

1. Wrong tag icons — the "spectral tag that did nothing" was Skip Tag drawing
   the Ethereal atlas cell because `TAG_TYPE_*` enum order was indexed directly
   into `g_tags_tex_coords` rather than the reference `pos` cell order.
2. Collected tags drew twice in-game: the old top-right `game_draw_tag_queue()`
   and the row above the deck count in `game_draw_deck()`.
3. Tags had no explanation and no focus stop on PSP: blind-select tag icons were
   not reachable, collection tag popups had an empty description, and no tag
   tooltip existed.

## Changes

- `TagConfig` metadata in `tag_data.c`: `s_tag_atlas_cell[TAG_TYPE_COUNT]` +
  `tag_atlas_cell()` maps every tag type to its reference `tags.png` cell
  (`game.lua:230-253`), and `s_tag_descriptions[TAG_TYPE_COUNT]` +
  `tag_get_description()` carries the 24 reference explanations
  (`localization/en-us.lua:2612-2791`). `tag_get_name()` moved to `tag_data.c`
  so metadata-only consumers can link the table without the effect engine.
- Atlas mapping applied at all draw sites: blind-select tag badge, in-game
  collected tags, collection grid. The duplicate top-right in-game queue is
  deleted; collected tags draw only above the deck count.
- Tag inspection on PSP:
  - Blind select: `INPUT_FOCUSED_ZONE_BLIND_TAG`; LEFT from Skip Blind focuses
    the awarded-tag icon, RIGHT returns, UP returns to the blind, CROSS inspects
    without skipping. `ui_update_blind_select()` rings the icon;
    `ui_blind_select_draw()` calls `game_draw_tag_hint_at()`.
  - In-game: `INPUT_FOCUSED_ZONE_TAG`; UP from the focused DECK pile enters,
    LEFT/RIGHT cycles the queue (wraps), DOWN returns. `game_draw_deck()` rings
    the focused tag and calls `game_draw_tag_hint_at()`.
  - Collection: `coll_item_popup()` fills the description line; collection
    cell art uses `tag_atlas_cell()`.
- `game_draw_tag_hint_at()` in `draw_hints.c` wraps the description into the
  existing dark hint panel, clamped inside the canvas/sidebar.
- Docs updated: tags, blind-select, ingame, input-matrix, feature-parity.

## Verification approach

- Focused host suites, including a new `test_tag_hint` suite linking the real
  `draw_hints.c`.
- `test_game_state` drives the real Ethereal Tag → `SHOP/BOOSTER_HAND` transition
  and asserts 2 spectral cards are generated.
- `make edit-gate`, full host loop, PSP build + headless QA smoke, docs checks.

## Record

- Change record: `docs/changes/CHG-2964-tag-ui.md`.
- Spec: `docs/design/specs/tags.md`.
