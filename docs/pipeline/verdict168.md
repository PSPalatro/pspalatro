---
type: doc
status: done
area: project
tags: [verdict168]
---

Verdict: FAIL

**PR:** #1141 — `fix(psp): joker tooltip hidden behind sidebar in shop (PSP-168)` (CLOSED, not merged)

**Gates:** make dev ✅, make test ✅, make pre-merge-check ✅

**Assessment:**
- Fix was not merged. The joker tooltip still uses `joker->draw.x/y` (legacy DrawObject positions at ~200,140) instead of UI tree node positions.
- `game_draw_joker_hint()` in `src/draw_hints.c:150` passes `joker->draw.x, joker->draw.y` to `game_draw_hint()`, placing tooltip at wrong coordinates.
- No sidebar boundary clamp added in `game_draw_hint()`.
- The consumable zone tooltip correctly uses `ui_find_by_id(g_shop_root, 431)` (line 881), showing the pattern the fix should follow.

**Blocker:** A new PR must be created to anchor joker tooltip to UI tree node (id=430) and add sidebar boundary clamp.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
