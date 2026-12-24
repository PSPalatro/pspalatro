---
type: doc
status: done
area: project
tags: [ui, collection, unlock]
---

# Plan: #2855 — locked decks preview the locked card back

**Current** — implemented for #2855; once landed it is the record of the decision.
**Issue:** [#2855](https://github.com/scotthawes/PSP-latro/issues/2855)

## Fault

`post_build_card_preview()` and the deck-change refresh in
`ui_update_run_setup_data()` read `g_deck_tex_coords[deck]` without checking
`game_deck_unlocked(deck)`. A locked deck therefore previewed the real back the
player had not unlocked. The reference (`back.lua:16`, `back.lua:103`) draws the
locked back `(285,1)` from the centers atlas when a deck is locked; #2851 already
added that sprite as `g_card_back_locked`.

## Fix

- Added `deck_preview_back_uv()` in `src/ui/ui_run_setup.c`: locked decks return
  `g_card_back_locked`, unlocked decks return `g_deck_tex_coords[deck]`, and the
  existing 8BitDeck fallback when Enhancers is unavailable is preserved.
- Routed both preview builders through the helper.
- Added a host regression in `test_run_setup_components` covering the initial
  locked preview and the deck-change refresh in both directions, plus the
  `game_peek_save_run` stub and textual-include prerequisites the suite needs when
  it calls `ui_update_run_setup_data()`.

## Verification approach

- `make -C tests/unit test_run_setup_components test_run_setup_def` and run both.
- `edit-gate --base origin/main`.

## Record

- Change record: `docs/changes/CHG-2855-locked-deck-preview.md`.
