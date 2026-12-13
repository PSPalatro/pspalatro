---
type: doc
status: done
area: project
tags: [chg, goldens]
---

# CHG-2191-settings-golden-stale-refresh

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-10 |
| Last updated | 2026-10-10 |
| Owner | build agent |

## Context

`make golden-sweep` failed `settings` at 30325 px over tolerance — the largest
diff in the sweep, 23% of the frame. The frame was captured 2026-09-20 in
`9c1f6237` (#1687, the COLOR_BACK_ORANGE byte-order guard).

Settings is a MENU substage, and the golden deliberately frames it as a player
reaches it: `main.c:685-692` enters it through `options_on_settings()` so the menu
chrome behind the panel is present, and #1490 pins that the chrome is *dimmed*
rather than drawn at full brightness. That makes this screen strictly more
sensitive to menu-chrome changes than a standalone one, and `src/ui/ui_menu.c`
has moved since: `eb67301d` (deleted the overlay container's unreachable fade
machinery) and `62b18348` (phase transitions slide the stage UI away and back).

## Approach

Re-record the frame at `blinds:1` against the current build, rather than
re-anchoring the record or waiving the diff.

Re-anchoring (as #2147 and #2083 did) is for goldens whose pixels are still
correct but whose `game_build` label drifted. That is not this case — the pixels
are genuinely stale, so an anchor edit would have left a known-wrong golden in
place. Waiving picks the screen out of the gate entirely, which loses the only
regression signal this screen has (#2109: the host suite weak-stubs its draw).

Cost: the frame is re-derived, so any real blind-select regression captured after
2026-09-29 is now invisible. Accepted — it was already invisible against the
stale frame.

## Tasks

- [x] Reproduce the diff on current `github/main` (`make golden-sweep`)
- [x] Identify the landed change responsible (#1736 / #1827, menu chrome)
- [x] Re-record `settings` at `settings:6`
- [x] Confirm `0 px over tolerance` against the frame's own anchor
- [x] Re-run `make golden-sweep` — 20/20

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification (if UI change) — pixel comparison only; the frame was
      compared by the harness against its own anchor, not by eye

## Context sync

- [x] No — change is internal, no context update needed

## Notes

Recorded in the same change as #2190 (blinds) and #2192 (booster), which failed
the same sweep for the same reason. Three screens, one cause class: a feature
landed on a screen nobody re-captured.

Note the asymmetry this exposes: this screen has the *most* chrome-dependent
goldens (it pins dimming of the menu behind it, #1490) and therefore drift-by-menu
will keep returning to it faster than to any other screen. Any future menu-chrome
work should re-capture `settings` and `shop` together.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
