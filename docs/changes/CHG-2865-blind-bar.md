---
type: doc
status: in-progress
area: project
tags: [ingame,panel,ui]
---

# CHG-2865-blind-bar

Issue: https://github.com/scotthawes/PSP-latro/issues/2865

## What was there

A 200x8 rounded fill centred on the play area (`PANEL_TABLE_X + PANEL_TABLE_W/2`),
at `PANEL_BLIND_BAR_Y` 138 in the gap between the header and the scored row. It
tracked `g_game_state.scoring.score / blind_score` through a spring, and coloured
itself blue under 75%, yellow above, green at 100%. #2746 had already removed its
dark track, which left the fill alone on the felt.

## What changed

- `src/screen/ingame.c` — the drawing block and its spring are gone.
- `src/ui/panel_rects.h` — `PANEL_BLIND_BAR_W/H/Y` are gone.
- `src/ui/panel.c` — the static asserts that pinned the bar's row are gone; the
  `134..150` gap is now simply empty play area.
- `docs/design/specs/ingame.md` — the paragraph that specified the bar now
  records its removal and why.

Nothing else read the bar: the blind's chip requirement and the running score are
sidebar content, and they were never sourced from this block.

## Goldens

The ingame frames change. They are already stale from #2851's collection frames,
and are not re-recorded here for the same reason.
