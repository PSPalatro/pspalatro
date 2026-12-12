---
type: change
status: archived
area: project
tags: [chg, layout,reference]
created: |
---

# CHG-1332-layout-reference

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

`ui_layout()` in `src/ui/ui.c` already turns a declared tree into geometry, but
the blind-select screen described the same geometry twice: 3 cards x 12 nodes
were positioned by a 116-line post-layout fixup (`ui_find_by_id()` plus absolute
`x/y/w/h` writes) and a boss-only override block, because the `UI_ZSTACK` branch
had no way to say "this child sits at +12,+116 and is 60x10" — it could only
centre a child in the shared box.

That is GH #1332 generalised: the declarative layer is decorative wherever a
screen re-applies coordinates after `ui_layout()` returns.

## Approach

1. **A declared slot on the node.** `struct UINode` gains `off_x`/`off_y`
   (`src/ui.h`), honoured only by the `UI_ZSTACK` branch: the child's origin is
   shifted before the existing halign/valign maths runs. `ui_pool_alloc()`
   memsets the node, so a default of 0 reproduces today's behaviour for every
   existing node — inert unless a child declares an offset.
2. **A hidden child is still positioned.** The ZSTACK branch used to `continue`
   on `!c->visible`. Visibility is a draw-time property for `ui_draw()`, but the
   blind card builds its tag icon hidden and `ui_build_blind_select()` reveals it
   every frame — with the skip, that node had no geometry at all and only the
   post-layout fixup made it appear. The skip is gone, so a screen may show a
   node later and trust the layout's geometry.
3. **Declare the blind card slots where the nodes are created.** `card_slot()`
   sets offset, size and START alignment next to the node it belongs to. Every
   coordinate is carried over unchanged — all 12 table entries and all 5 boss
   overrides were cross-checked one by one against the deleted code.
4. **Delete the second description.** The fixup block, the boss override block
   and the redundant `card->w/h = 105/225` writes are gone: the card's size
   already comes from `ui_zstack(card_w, card_h)` via `min_w`/`min_h`, and the
   hbox slot maths reproduces 105x225.

Out of scope on purpose: `ui_run_setup.c` (112 absolute assignments) and
`sidebar.c` (98) carry the same defect at a larger size, and the HBOX/VBOX
branches still skip hidden children — a hidden row there keeps no geometry. This
change lands the mechanism and one reference screen so the wider migration has
something to copy.

## Tasks

- [x] `off_x`/`off_y` on `struct UINode`, honoured by the ZSTACK branch
- [x] Hidden ZSTACK children are laid out (the tag-icon defect above)
- [x] Blind card slots declared at creation; fixup + boss blocks deleted
- [x] Unit test: a declared offset places the node, an unset offset still centres
- [x] Golden frames byte-identical; full host suite green

## Verification

- [x] Build: `make golden-test` builds the EBOOT — `SELFCHECK PASS` (tex byte-identical)
      and `OK: all 36 manifest entries reachable`
- [x] Tests: `make test` — all suites passed; new case in `tests/unit/test_ui_tree.c`
      ("ZSTACK child offsets place the node; unset offsets still centre")
- [x] Visual, blind select: `make golden-test GOLDEN_SCREENS=blinds:1` →
      **GOLDEN PASS [blinds]** with `pixels_over_tolerance: 0` and
      `max_channel_diff_any_pixel: 0` — pixel-exact, not merely inside the 8/0.5%
      tolerance. Measured against a control build of unmodified `github/main` at
      the same runtime, which reproduces the committed golden byte-for-byte, so
      this is an exact comparison rather than a tolerance pass.
- [x] Visual, other screens: full `GOLDEN_SCREENS` set (menu, title, blinds,
      ingame, shop) — see the run log; each frame must be pixel-exact too, since
      step 2 changes shared engine code.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- The first cut of this change passed the golden *inside tolerance* while 112
  pixels differed: the two tag icons had vanished. Bisecting the two captured
  frames located them (8x8, x 144/257, y 200-207) and showed the `visible` skip
  in the ZSTACK branch as the cause. The control build was what made this
  visible — a tolerance-only gate would have shipped it.
- `off_x`/`off_y` is a *layout* field only: halign/valign are read by
  `ui_layout()` and nowhere in the draw path, so declaring a slot cannot change
  how a label renders inside its own box.
- Per-frame visibility and `no_fill` for the boss tag lines, the SKIP pill and
  the description labels come from `ui_build_blind_select()` every frame, which
  is why the fixup's `visible = true` writes were not carried over.
- Follow-up: `ui_run_setup.c` is the next candidate for the same treatment.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
