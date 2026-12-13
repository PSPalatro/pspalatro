---
type: doc
status: done
area: project
tags: [change, sidebar, frame, 2466]
---

# CHG-2466-sidebar-frame

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

The sidebar's frame had no owner. `ui_build_sidebar()` never set its root's
x/y/w/h, so every host reproduced the documented origin (`4,0,118,272`,
`docs/design/specs/sidebar.md`) its own way:

- blinds, in-game and shop prepended a `ui_spacer(4, 0)` to the host hbox;
- the overlay zone tables baked the same subtraction into the data:
  `off_x = absolute - 4`;
- cashout gave the sidebar no spacer at all, laid the tree out at x=0, and then
  patched `sb->x = SIDEBAR_X` **after** layout.

The last one is the defect this ticket names. The patch moved the panel's own
rect but not its children, which had already been placed relative to x=0: every
widget overlay stayed 4px left of its panel and of its value. The committed
`cashout_frame_120.png` shows the Run Info tile border at x=41–43 while
`blinds`/`ingame`/`shop` show it at x=45–47. The suite and the golden both
accepted it, because nothing asserted that a widget and its value were laid out
against the same origin.

The shop carried the same ownership gap in a different shape: its sidebar root
was a VBOX so the sign could flex, and the stat nodes added as VBOX children
inflated the layout-computed height past 272. The host then capped `sb->h` after
layout to keep the baked texture from stretching. Two hosts, two post-layout
repairs, one missing owner.

## Approach

Move the frame into the module and delete the repairs:

- **`ui_build_sidebar()` produces its own rect.** The root is a ZSTACK for every
  variant with `min_w = SIDEBAR_X + SIDEBAR_W`, `min_h = SIDEBAR_H`,
  `margin[3] = SIDEBAR_X`, `margin[0] = SIDEBAR_Y`. The margin is the origin the
  layout engine adds to the slot the host offers, so an hbox (advance by
  `min_w`) and a zstack (cashout, offered the whole screen) both resolve
  `4,0,118,272`. `min_w` is the frame's **footprint** — origin plus width — which
  is why the content columns still start at 122 without a host spacer.
- **One coordinate system in the tables.** `SidebarZoneRect` keeps only the
  absolute rect the widget draws at; `off_x`/`off_y` are gone. A new
  `sidebar_place_overlay()` derives the container-relative declaration from that
  absolute rect and the module's own `SIDEBAR_X`/`SIDEBAR_Y`, in one place. The
  zone-3 rows that used to state `4/62/54` by hand now go through the same
  helper.
- **Cashout builds like the others.** The post-layout root patch is deleted. The
  panel, its children and its values are all placed by the one layout call the
  draw path already makes.
- **The shop stops choosing a different container.** Its root is the same
  ZSTACK; the sign info box is an absolute child at `(0, 7)` — reproducing the
  5px spacer + 2px gap the VBOX used to contribute — and the two post-layout
  height caps (shop and cashout) are deleted. The module's declared height is
  the laid-out height.
- **Hosts lose their spacers.** blinds, in-game and shop no longer prepend a 4px
  margin; the sidebar's own footprint leaves the content at x=122.

The user-visible result: every widget aligns with its panel and its own value on
every host, and the 4px cashout offset is gone.

## Tasks

- [x] Remove `off_x`/`off_y` from `SidebarZoneRect` and from both zone tables
- [x] Add `sidebar_place_overlay()` — absolute table rect → relative declaration
- [x] Give `ui_build_sidebar()` its own frame (origin margins + declared extent)
- [x] Make the shop variant a ZSTACK; place the sign info box absolutely
- [x] Delete the shop and cashout post-layout height/root patches
- [x] Remove the 4px host spacers from blinds, in-game and shop
- [x] Add one composition test per host (blinds, ingame, shop, cashout) via
      `tests/unit/sidebar_composition.h`
- [x] Prove the composition test fails on the pre-fix tree, then passes here
- [x] Re-record the goldens whose pixels move

## Verification

The composition test drives each real host builder at the production frame,
lays out, updates, and asserts two things: the sidebar's frame is
`4,0,118,272`, and each widget overlay's drawn rect contains its value's drawn
rect. On the pre-fix tree (tests added, source stashed) the cashout host failed:

```
  FAIL cashout: sidebar frame 0,0 118x272, documented 4,0 118x272
  FAIL cashout: score value rect 96,83 24x12 is outside its tile id 504 at 0,80 116x18
Assertion failed: (failures == 0), function test_cashout_sidebar_composition, file test_cashout_components.c, line 114.
```

The other three hosts passed before and after, which is the point: they had the
spacer, so their frame was already right; only cashout lacked the owner. After
the change all four report the documented frame and 8/8 widget–value pairs.

- [x] `make` (PSP EBOOT) passes
- [x] `make -C tests/unit run` passes
- [x] `make pre-merge-check` passes
- [x] Goldens: only screens whose pixels moved were re-recorded (see Notes)

## What I did not establish

- **Why the committed blinds/ingame/shop goldens already disagreed with their
  anchors before this change.** `check_golden_fixtures.py` reports all four
  sidebar screens as PRESUMED STALE (14 commits since their anchor touch their
  declared sources). This change does not move their pixels — measured against
  captures from the parent commit — so they were left alone. That pre-existing
  drift is real and still needs a separate re-record; re-recording them here
  would have folded an unrelated baseline change into this ticket.
- **The entry animation's `anim_off_y`.** The top-band offset is still written
  on the sidebar root and is still not cascaded to children (the known adjacent
  defect in spec #2463, out of scope for this ticket). This change does not make
  it worse, but does not fix it.
- **Whether a non-zero `SIDEBAR_Y` would be exercised.** The helper translates
  both axes, but the frame's y is 0 today, so only the x half has a visible
  test subject.

## Context sync

- [x] No — the frame contract is now stated at its implementation and in this
      record; `docs/design/specs/sidebar.md` already documents `4,0,118,272` and
      needed no change. No file ownership, key path, command or layer moved.

## Notes

- The tables' absolute y values were already origin-independent (the frame's y
  is 0), which is why only the x half of the old subtraction was visibly wrong.
  The helper applies both axes uniformly so a future non-zero `SIDEBAR_Y` cannot
  reintroduce the same class of bug on the y axis only.
- The shop's VBOX was not merely redundant: it was the thing that made the root
  taller than 272 and forced the cap. Removing the container choice removed the
  reason for the cap, which is why both went in this change rather than one
  being left as "different concern".
- **Golden evidence.** Frames were captured from the parent commit (`4a339e6e`,
  before the source change) and from the source commit (`c5bb47aa`, after) with
  the same runtime, seed and frame index. `blinds`, `ingame` and `shop` were
  byte-identical (`cmp`) between the two captures, so their records were not
  touched. `cashout` moved, and is the only golden re-recorded. Its new anchor
  is `v0.14.2-1943-gc5bb47aa` — the commit this record lands with; the frame
  itself is `sha256 fe0005ef2eca…` (full value in `golden.json`).

## See Also

- [[docs/design/specs/sidebar.md|Sidebar spec]] — documents the frame `4,0,118,272`
- [[docs/changes/CHG-2461-cashout-slide.md|CHG-2461]] — the same host's previous
  post-layout repair, on the slide rather than the frame
- [[docs/adr/ADR-0002-screen-root-slot-seam|ADR-0002]] — root ownership, unchanged
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
