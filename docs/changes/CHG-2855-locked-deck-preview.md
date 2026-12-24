---
type: doc
status: done
area: project
tags: [ui, collection, unlock]
---

# CHG-2855-locked-deck-preview

Issue: https://github.com/scotthawes/PSP-latro/issues/2855

| Field | Value |
|-------|-------|
| Created | 2026-12-23 |
| Last updated | 2026-12-23 |
| Owner | build agent |

## Context

The run-setup card preview read `g_deck_tex_coords[deck]` directly for every deck,
locked or not, so a locked deck displayed the back art the player had not earned.
The reference (`back.lua:16`, `back.lua:103`) uses `(unlocked and center.pos) or
{x = 4, y = 0}` — the locked back at `(285, 1)` of the centers atlas, already
carried as `g_card_back_locked` by #2851 for the collection grid.

## Approach

- Add `deck_preview_back_uv()` in `src/ui/ui_run_setup.c` as the single rule for
  the run-setup preview back: unlocked decks use `g_deck_tex_coords[deck]`, locked
  decks use `g_card_back_locked`, and the existing 8BitDeck fallback is unchanged.
- Use it from both preview builders: `post_build_card_preview()` and the
  deck-change refresh path inside `ui_update_run_setup_data()`.
- Extend `test_run_setup_components` to pin the locked preview UV on initial build
  and on both directions of the deck-change refresh, and add the missing
  textual-include prerequisites plus a `game_peek_save_run` stub needed now that
  the suite exercises `ui_update_run_setup_data()`.

## Tasks

- Replaced both direct `g_deck_tex_coords` preview reads with `deck_preview_back_uv()`.
- Added `test_locked_deck_preview_back` to `tests/unit/test_run_setup_components.c`.
- Added `ui_run_setup.c` / `ui_common.c` prerequisites for the RSU suite and its
  `game_peek_save_run` stub.
- Documented the fix in `docs/plans/2855-locked-deck-preview.md` and linked it in
  `docs/README.md`.

## Verification

- [x] `test_run_setup_components` passes (including new locked/unlocked preview cases)
- [x] `test_run_setup_def` passes
- [x] `bash scripts/gates/edit-gate.sh --base origin/main` (run after final edit)
- [ ] Visual verification — covered by UINode UV assertions; no emulator frame needed

## Context sync

- [x] No — change is a localised UI rule; the documentation map links the plan.

## Notes

The preview now distinguishes locked and unlocked backs in both the initial build
and the deck-carousel refresh; the locked back uses the same `g_card_back_locked`
sprite as the collection's undiscovered deck cells.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
