---
type: doc
status: done
area: project
tags: [ui, menu]
---

# CHG-2774-ace-title-card

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

The reference Balatro main menu puts a card on the title screen: `Game:main_menu()`
builds a one-card `CardArea` of `type = 'title'`, emplaces an Ace of Spades
(`G.P_CARDS.S_A`) at `1.2*CARD_W*SC_scale`, bonds the `balatro.png` wordmark
sprite to that CardArea, and materialises the card from white
(`~/.balatro-ref/game_unpacked/game.lua:1557-1611`).

The port implemented this in #201 (`5e409cc`), then `f121d50b` removed the node:
`g_button_title_card = NULL; // keep NULL — Ace card replaced by balatro.png`.
`draw_menu_title_card()` stayed in `src/screen/menu.c` but became unreachable in
a real build. The menu-draw unit test only exercises it by injecting a node, so
the regression was invisible to every gate.

## Approach

- Recreate `g_button_title_card` in `ui_build_main_menu()` as an invisible,
  non-focusable label node. It exists only to carry `anim_alpha`, `anim_scale`
  and `anim_off_y`; `game_draw_menu()` draws the card itself before the UI tree.
- Centre the card on the live logo node (`g_logo_node->y + h/2`) instead of the
  old pre-#2732 `y=4`, so it stays behind the 220×143 wordmark as the menu
  layout changes. The reference's `1.2*CARD_W*SC_scale` is 1.32× a normal card;
  with the 1.2 entry scale the base is 1.10× normal, so the card lands at
  ~45×61 instead of the old 108×144 that dominated the wordmark.
- Drop the duplicate `"BALATRO"` text overlay: the wordmark sprite is the art,
  and the old text colour was not gold.
- Pin production-tree creation in `test_ui_tree.c`, which links
  `ui/ui_menu.c`; `test_menu_draw.c` cannot see this because it injects its own
  node.

Deliberately not included: the reference's slow title-card tilt/bob and the
splash-screen Joker/vortex. The tilt would need the draw stub to distinguish a
title-card rotation from the transition-card path, and the vortex is the
200-card fill-rate risk PSP-206 removed. Both are follow-ups if wanted.

## Tasks

- [x] `src/ui/ui_menu.c`: create the invisible, non-focusable `g_button_title_card` node.
- [x] `src/screen/menu.c`: centre the card on the logo, remove the text overlay, pass `anim_off_y`.
- [x] `tests/unit/test_ui_tree.c`: assert the node exists, is a root child, and is not focusable.
- [x] `docs/design/specs/main-menu.md` and `animation-timing.md`: record the card and the corrected logo source size.
- [x] Re-record the `menu` golden and confirm the card is visible.

## Verification

- [x] `make edit-gate`
- [ ] `make landing-gate` — pixel stage refused while another session held PPSSPP; boot markers passed, retry when the host is free
- [x] Visual verification: `menu` golden re-recorded at the reference 1.32× card size (verified 0 px over tolerance)

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

The node is `visible = false` on purpose. The draw path only checks for a
non-NULL node; leaving it visible would make `ui_draw()` visit an empty label
and would put a dead node in the visual tree. `test_ui_tree` pins both the
existence and the non-focusability, because a focusable title card would take
a d-pad step away from PLAY.

The first cut kept the historical `90×120` base (108×144 at 1.2), which
dominated the wordmark. Review against the reference (`1.32×` a normal card)
reduced it to the `45×61` final above.

## See Also

- Issue #2774 — this change.
- #201 — the original Ace-card landing (`5e409cc`).
- `~/.balatro-ref/game_unpacked/game.lua:1557-1611` — the reference composition.
- [[docs/design/specs/main-menu|Main Menu spec]]
- [[docs/changes/INDEX|Change index]]
