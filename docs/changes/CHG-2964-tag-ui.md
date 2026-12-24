---
type: doc
status: done
area: project
tags: [tags, ui, bugfix]
---

# CHG-2964-tag-ui

Issue: https://github.com/scotthawes/PSP-latro/issues/2964

| Field | Value |
|-------|-------|
| Created | 2026-12-23 |
| Last updated | 2026-12-23 |
| Owner | build agent |

## Context

Play-testing #2960 surfaced three tag UI defects:

- The "spectral tag that did nothing" was an icon bug: `TAG_TYPE_*` enum order
  was used directly as the `tags.png` cell index, while the reference atlas uses
  `game.lua:230-253` `pos`. Skip Tag (21) therefore drew Ethereal's cell
  `(3,3)` and paid $5 instead of opening a Spectral Pack.
- Collected tags rendered twice in-game: `game_draw_tag_queue()` at top-right
  plus `game_draw_deck()` above the deck count.
- Tags were unexplained and unreachable: blind-select tag icons were not a
  focus stop, collection tag popups left the description blank, and no tag
  tooltip existed.

## Approach

- Add `s_tag_atlas_cell[]` / `tag_atlas_cell()` (all 24 tags mapped to reference
  `pos` cells) and `s_tag_descriptions[]` / `tag_get_description()` (reference
  localization/en-us.lua:2612-2791) in `tag_data.c`; move `tag_get_name()` there
  so metadata-only suites can link it.
- Use `tag_atlas_cell()` in blind-select, in-game deck tag row and collection
  grid. Delete the duplicate top-right `game_draw_tag_queue()`.
- Add tag focus navigation and tooltips:
  - Blind select: `INPUT_FOCUSED_ZONE_BLIND_TAG` (LEFT from Skip Blind, RIGHT
    back, UP to blind, CROSS inspect-only), focus ring and
    `game_draw_tag_hint_at()`.
  - In-game: `INPUT_FOCUSED_ZONE_TAG` (UP from DECK, LEFT/RIGHT cycle, DOWN back),
    focus outline and `game_draw_tag_hint_at()`.
  - Collection: popup description line uses `tag_get_description()`.
- Implement `game_draw_tag_hint_at()` in `draw_hints.c` with word-wrap into the
  existing dark hint panel and canvas/sidebar clamping.
- Add `test_tag_hint` suite; update docs, plan and parity notes.

## Tasks

- [x] Map all 24 tag types to reference atlas cells at every draw site.
- [x] Remove the duplicate in-game tag display.
- [x] Add reference descriptions to collection and tag tooltips.
- [x] Add free focus navigation and tooltips for blind-select and in-game tags.
- [x] Add regressions: atlas mapping, descriptions, hint wrapping, focus flow,
  collection art/popup, and real Ethereal skip → Spectral pack transition.
- [x] Update tags/blind-select/ingame/input-matrix/parity docs and CHG/plan.

## Verification

- [x] Focused host suites pass: `test_tag_system` (80 PASS), `test_tag_hint`,
      `test_blinds_builder` (185 checks), `test_collection_runinfo_focus`,
      `test_input_matrix`, `test_events_actions_blind_booster`,
      `test_game_state`, `test_draw_gameplay`.
- [x] `make edit-gate` with Python 3.12 on PATH: build ok, 49 diff-linked
      suites pass in 28s of 600s; `make -C tests/unit all -j8` builds all 122
      host suites rc=0.
- [x] PSPSDK build `make -j8 EBOOT.PBP EBOOT_QA.PBP` rc=0 (QA package built
      for the next run; interactive/headless smoke deferred to the rebuild
      requested by the user).
- [x] `python3 scripts/check-doc-index.py` (182 documents),
      `python3 scripts/check-docs-portable.py`, `python3 scripts/doc-status.py --check`,
      `bash scripts/check-context.sh`, `bash scripts/check-chg-record.sh` and
      `python3 scripts/gates/gen_path_map.py --check` all rc=0.

## Context sync

- [x] No — internal gameplay/UI fix; specs and docs updated, no
      architecture/file-ownership change. `bash scripts/check-context.sh`
      checked below.

## Notes

- Tag effects are unchanged from #2960; Ethereal Tag was already implemented as
  a normal Spectral pack. The report came from Skip Tag displaying the Ethereal
  icon because of the enum/atlas index mismatch.
- `test_game_state` now drives the real `game_go_to_next_blind()` +
  `game_transition_advance()` path for Ethereal Tag and asserts the spectral
  pack content is generated (`SHOP/BOOSTER_HAND`, 2 available spectral cards).
- Goldens skipped per session direction.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
