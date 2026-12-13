---
type: doc
status: in-progress
area: project
tags: [runinfo,focus,ui]
---

# CHG-2880-runinfo-focus

Issue: https://github.com/scotthawes/PSP-latro/issues/2880
Artefact (agreed): `docs/design/wireframes/runinfo-d1.html`

## Two changes

**Focus is visible on entry.** The page has exactly one focusable node (Close), but
`ui_update_run_info` only ringed it while the input zone was
`RUN_INFO_CLOSE` — and nothing sets that zone until you scroll to the top and press
UP. A freshly opened page showed no focus at all. The node is now ringed whenever
the page is up; the zone no longer blanks it.

**The scroll window is visible.** Ten of twelve hands are shown at a time and
nothing said so. `runinfo_draw_scroll_bar` draws a track and a gold thumb on the
panel's right edge; the thumb's length is the visible fraction and its position the
scroll. It is drawn after the tree so it sits on the panel, and it disappears when
everything fits.

## Tests

`test_collection_runinfo_focus` asserted the old rule in two places ("MENU zone
leaves no node focused", "leaving the zone clears focus"). Both now assert the
behaviour the owner asked for: the single-focus page keeps its ring, and exactly one
node is ever focused.

## Not done

The agreed page also has alternating row bands and full column labels; the existing
table already carries a header row (Lv/Hand/Ch/Mu/Pl) and per-row backgrounds, so
those are cosmetic follow-ups rather than part of this change.
