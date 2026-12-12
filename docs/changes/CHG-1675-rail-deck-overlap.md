# CHG-1675-rail-deck-overlap

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

Of #1675's three sub-claims, two are the design working as specified and one is a real overlap:

1. **"PLAY lacks colour" — not a defect.** With no cards selected the update path (`ingame.c`, case 83)
   sets `COLOR_DARK_GREY_2` deliberately (spec §7: grey/disabled when no selection or no hands). The
   host suite asserts both directions (disabled grey with no selection, green/red with one). The frame
   shows the grey pill exactly as specified.
2. **"Empty space left of Play" — not a defect.** It is the selected-count label (userdata 131), hidden
   when nothing is selected (`visible = false`, case 131) and showing "n/8 Sel" otherwise. Hidden but
   layout-occupying, by design.
3. **Deck count inside the DISCARD pill — the defect.** `game_draw_deck` drew "40/52" centered at
   (pile center 424, pile bottom + 8 = 249). The bottom rail's DISCARD pill occupies x384–472 y238–264
   (proven by a host probe dumping post-layout rects: `ud=84 vis=1 rect=(384,238,88,26)`). The white
   count drew directly over the pill — readable, but the two elements share pixels.

## Approach

One Y in `game_draw_deck` (`src/draw_gameplay.c`): `DRAW_DECK_Y + CARD_HEIGHT + 8.0f` →
`DRAW_DECK_Y - 14.0f`, putting the count above the pile on felt. Rejected alternatives: narrowing the
rail (needs ~70 px to clear x400; PLAY/DISCARD labels already sit near their minimums — the #1679
class), moving the pile (drags focus frame + peek button + pile art for a label problem), drawing the
count below the rail (screen edge, no room). Above-pile verified felt in the card-select state; caveat
recorded in-code: a max-size hand's rightmost card can reach x~411 up high, so a ~4 px graze at the
count's left edge is possible in big-hand states (not observed).

## Verification

- Sensitive diff (per-channel > 8) of treatment vs the tip frame: 175 px changed, in exactly two bands —
  y177–184 x413–434 (label appears above pile) and y245–252 x411–434 (label gone from the pill). No
  other pixel moved, so the shelf, rail, cards and pile are untouched.
- Re-recorded with `--screens "ingame:2"` (only the 3 ingame files move), then GOLDEN PASS byte-exact.
- Host probe (throwaway `probe_rail.c`, NOT committed — same link set as the IG suite) confirmed every
  rail child present, visible and correctly rect-placed before the fix was judged; the IG suite's
  enable/disable assertions cover the logic.

## Measurement lessons (the expensive part of this lane)

- **An absolute-brightness scan misses small text; a treatment-vs-control diff does not.** The first
  reads used "sum > 600" and concluded the moved label was absent — the BODY-font glyphs never cross
  that threshold. The > 8/channel diff found both bands immediately. Always diff against the control
  frame; never gate on an absolute brightness.
- **A passing golden does not mean "nothing changed".** The treatment frame passed against the old
  anchor (175 px < 652 budget) WITH the fix already in effect — which sent the lane down a phantom
  stale-binary hunt (unity-dep forensics, forced rebuilds, preprocessor checks), all negative. The
  verdict to read is the ratio/over count, and a small over-count after a label move is the fix
  confirming itself, not drift.
- The phantom hunt did confirm one fact worth keeping: `main.d` dep tracking is live (`-MMD`,
  `draw_gameplay.c` listed), so incremental PSP rebuilds after editing unity-included TUs are sound —
  no `touch` or clean needed. (The `touch src/main.c` issued mid-hunt left no content diff.)
