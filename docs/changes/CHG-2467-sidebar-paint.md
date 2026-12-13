---
type: doc
status: done
area: project
tags: [change, sidebar, paint, layer, 2467]
---

# CHG-2467-sidebar-paint

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-20 |
| Last updated | 2026-10-20 |
| Owner | build agent |

## Context

The sidebar's pixels had **two paint owners**. `draw_screen_chrome()`
(`src/draw_gameplay.c`) blitted the baked panel, the widget overlays and the phase
sign **before** the host tree, while the panel's values are labels **inside** that
tree. A full-screen dim that is a node in the host tree therefore landed between
the two, and the phase decided which half it covered.

The parent spec (#2463) measured it on the committed goldens: the same sidebar
pixel reads bright on shop, ~55% on booster and ~40% on cashout, while the value
text beside it is identical on all three. **The panel dimmed; its numbers did
not.** The panel also declares `layer = 2` while cashout's backdrop declares
`OVERLAY_LAYER_BACKDROP` (10), but cashout appends the sidebar *after* the def
table builds the backdrop and never sorted the tree, so the layer was a
declaration nothing honoured.

The second entry point made the split reproducible: `draw_sidebar_overlays()` was
public and painted the panel from `root`, so any host could (and all four did)
order the art before the tree.

## Approach

**The art is painted by a node, at the node's place in the walk.** A container may
now declare `variant.draw_func` (`src/ui/ui.h`, called from `ui_draw()`): it runs
after the node's fill, before its children and before the child scissor. The
sidebar root sets it to `sidebar_paint_art()` (`src/ui/sidebar.c`), which is the
one owner of the panel's pixels — baked texture, widget overlays and sign:

- the baked quad is drawn at the panel node's own rect (the widget overlays were
  already found by id, now inside the panel's **subtree** rather than through the
  router, so the module paints in a standalone tree too);
- the sign moves in because it is art inside the panel. Leaving it in a pre-tree
  call would have re-created the same split for the marquee's pixels. #2311's
  one-owner guard is unchanged: the hook is now the sign's only caller.

**The chrome entry point stops drawing.** `draw_screen_chrome(root)` still exists
and is still the hosts' one call, but its output is now ordered with the tree: it
calls `shop_tex_init()` and `ui_sidebar_bind_chrome_textures()` — the texture array
is `draw_gameplay.c`'s owned lazy array (`docs/render-ownership.md`), so the entry
point hands it over and the tree decides when it is painted. `draw_sidebar_overlays()`
is deleted, so the pre-tree path no longer exists to be called.

**Cashout honours its own layer.** `ui_build_cashout()` calls `ui_sort_layer_walk()`
after appending the sidebar, so the panel (2) sits behind the cashout backdrop (10)
and the dim covers the panel **and** its values.

**A substage with no tree still draws the panel.** The shop hoists the chrome call
above its substage switch (#1832) so every substage gets the sidebar; the run-info
and pause layers opened *from* the shop keep `sub_stage` and match no case, so no
shop tree — and now no panel — would be drawn. The switch's `default:` draws the
sidebar's own subtree (`ui_update_sidebar_data()` + `ui_draw(sidebar)`), which is
art and values together, and the overlay that follows dims both. Presence across
phases is #2468's; this only stops the pixel that was there from disappearing.

**Not changed:** widget/zone geometry, the sign's guard, the boosters' deliberate
foreground treatment (`src/screen/shop.c` draws the shop tree, sidebar included,
after the pack's backdrop), and the entry animation's uncascaded `anim_off_y`
(a known adjacent defect, see "What I did not establish").

## Tasks

- [x] Container paint hook in `ui_draw()` + its contract in `src/ui/ui.h`
- [x] `sidebar_paint_art()`: baked panel, widget overlays and sign at the panel's layer
- [x] `draw_sidebar_overlays()` deleted; `draw_screen_chrome()` reduced to binding the textures
- [x] `ui_build_cashout()` sorts its tree after the sidebar is appended
- [x] The shop's unhandled substages (run-info/pause opened from the shop) draw the
      panel's subtree, so the hoisted chrome call still leaves a panel on screen
- [x] Paint-layer test in `tests/unit/test_sidebar.c` (records the draw sequence)
- [x] Sign one-owner test rewritten to drive the paint hook through `ui_draw()`
- [x] Prove the paint-layer test fails on the pre-fix behaviour, then passes
- [x] Re-record only the screens whose pixels move, each verified against its own second capture
- [x] `golden.json`: `src/ui/sidebar.c` added to `booster`/`booster_hand` `sources` — the map did not name the file that draws their sidebar
- [x] This record + its `docs/changes/rows/` fragment

## Verification

Everything below was run on this branch (macOS, PPSSPP 1.20.4, worktree
`worktree-2467`, runtime `$HOME/.config/ppsspp/PSP/GAME/PSPalatro-worktree-2467`).

### The paint-layer test

`test_sidebar_art_and_values_paint_at_one_layer` builds a host in the **committed
order** — a full-screen backdrop node first, the sidebar appended after it, which
is what cashout and the booster pack do — arms the baked path, records the frame's
draw sequence and asserts:

```
assert(art >= 0);                     /* the art is painted at the sidebar's node, by the walk */
assert(art_draws == 1);               /* and by nobody else: a pre-tree blit would be a second owner */
assert(dim >= 0 && value >= 0);
assert(art < value);                  /* the panel paints under its own numbers */
assert((art < dim) == (value < dim)); /* one layer: the same side of the dim */
```

On the **pre-fix behaviour** (the hook removed: `sb->variant.draw_func = sidebar_paint_art;`
and `ui_draw()`'s hook call reverted, everything else in place so the suite links)
it fails, verbatim:

```
Assertion failed: (art >= 0), function test_sidebar_art_and_values_paint_at_one_layer, file test_sidebar.c, line 1421.
FAIL: the sidebar's art was not painted by the tree — its values are nodes in that tree, so a dim node in it can never cover the two together
  paint order: dim=0 art=-1 value=8 of 25 draws
```

With the hook restored:

```
  paint order: dim=0 art=1 value=20 of 37 draws
PASS: the sidebar's art and its values are painted at one layer (#2467)
```

### Gates

- [x] `make -C tests/unit run` — `All suites passed` (exit 0)
- [x] `make` — PSP EBOOT builds (exit 0)
- [x] `make test-visual`, cppcheck, per-file dev build — run by the gate below
- [x] Goldens: only screens whose pixels move were re-recorded, and each was verified by a second capture
- [x] `make pre-merge-check` — **exit 0** on `a4794100` (the golden commit). Step 2c
      ran the **full 25-screen sweep** (because `src/draw_core.c` is on the
      shared-infra deny-list) and reported `25 matched of 25 · 0 failing · 0
      flaking · 0 could not run`. Its verdict line is `golden gate: STALE (not a
      pass)` — the nine *pre-existing* stale anchors below, not this change:

```
golden gate: STALE (not a pass) — pixels matched, but in-scope anchor(s) are stale:
             booster_hand collection collection_detail collection_list deck_info
             ingame run_setup settings title
```

      Those nine were stale on `github/main` before this branch and are not in its
      pixel scope beyond the full sweep's courtesy comparison; all nine matched. The
      three screens this change moved now carry `v0.14.2-1975-g2d51019b`.

### Which goldens moved

Frames were captured from the pre-fix tree (parent commit, source stashed) and the
post-fix tree with the same runtime, seed and frame index, then compared raw:

| Screen | Pre-fix vs post-fix | Verdict |
|---|---|---|
| `blinds` | byte-identical | not re-recorded |
| `ingame` | byte-identical | not re-recorded |
| `shop` | byte-identical | not re-recorded |
| `booster_hand` | byte-identical | not re-recorded |
| `runinfo` | **1,020 px** differ (bbox x 10–89, y 45–250, max channel delta 217) | re-recorded |
| `cashout` | **1,052 px** differ (0.81% of the frame), bbox x 10–109, y 84–250, max channel delta 136 | re-recorded |
| `booster` | **30,837 px** differ (23.6%), bbox x 4–121, y 0–271, max channel delta 136 | re-recorded |

- **cashout**: the panel is dimmed by the backdrop either way; what moved is the
  panel's **values**, which now sit under the same dim as the panel (crop-level
  check: the money/hands/ante values go from bright to the panel's own level).
- **runinfo**: the first cut of this change removed the panel from the run-info
  layer entirely — the shop's hoisted chrome call no longer paints, and that layer's
  `sub_stage` matches no shop case, so no tree walk reached the panel. The shop's
  `default:` branch restores it by drawing the panel's own subtree. What moved
  against the committed golden is the panel's **values** (and the shop subtitle):
  the panel was art-only on this layer before (the empty-sidebar shape #1832 fixed
  for the pack substages), because the tree that holds the labels was never walked
  there. Art is byte-identical; the panel now reads as one object.

- **booster**: the pack screen's backdrop belongs to the *booster* tree, drawn
  before the shop tree, so the sidebar is above it. Both halves are now bright
  together instead of a dim panel with bright values. Making the pack dim the
  sidebar as well would be a host z-order change in `shop.c` (draw the shop tree
  before the pack root) and would darken the player's sidebar for the whole pack;
  it is left as the documented foreground treatment, and the split is gone either
  way — the outcome is "both bright", not "dark panel, bright text".

`make golden-update GOLDEN_UPDATE_ARGS='--screens "cashout:7 booster:9 runinfo:8"'`
re-recorded all three and re-captured **each against the anchor it had just written**:
every screen passed its own second capture with 0 px over tolerance, and cashout and
booster reproduced byte-for-byte across the two independent recordings (the same
`e0cb3dd3…`/`3a073ef1…` both times). The anchor is `v0.14.2-1975-g2d51019b` — the
source commit `2d51019b`, parent of the golden commit — and the recorded frames are
`cashout sha256 e0cb3dd369484e33…`, `booster sha256 3a073ef12a855f11…` and `runinfo
sha256 e1015ae12e0b21a3…` (full values in `tests/integration/golden/golden.json`).

**Pre-existing drift, stated rather than absorbed silently:** before this change the
committed `booster` golden did not match a capture of the current tree either (its
anchor is `v0.14.2-1737-g4dd7418d`, 200+ commits old), so its committed pixels were
already stale; its re-record now names the commit that produced them. `cashout`'s
committed frame *did* match the pre-fix tree exactly, so its movement is this
change and nothing else. `blinds`, `ingame`, `shop` and `booster_hand` moved by
zero bytes, so they were left alone even where the fixture checker calls them
"presumed stale" — re-recording them would fold unrelated history into this
ticket.

## What I did not establish

- **The entry animation still does not move the panel.** `anim_off_y` is written on
  the sidebar root and `ui_draw()` does not cascade it to children, so the panel and
  its values are both static (and the child scissor moves). The art paints at the
  node rect, i.e. exactly as static as the values — this change neither fixes nor
  worsens it, and cascading offsets would touch every animating container in the
  game, so it does not belong in a paint-ownership change.
- **Booster/dim parity across every phase.** See the booster note above: the pack's
  backdrop is in another tree. A phase that wants the sidebar dimmed behind a pack
  must order that tree, which this change does not do.
- **Presence.** Which phases show the sidebar, and pausing from ingame vs shop
  (parent spec stories 3 and 7), are #2468/#2469, not here.
- **`scripts/workflow/chg-new.sh` and the #2479 cutover.** It decided this record's
  row belonged in `docs/changes/INDEX.md` because it compares the issue id with
  `CUTOVER_ID=2479` (`2467 < 2479`), even though this branch is cut after the
  cutover. The row here was written as a `docs/changes/rows/` fragment, as the
  ticket requires and as `docs/project/CHANGE_RECORDS.md` describes; the scaffold's
  id-based test will keep sending any later issue numbered below 2479 back to the
  closed table. Not changed here.

## Context sync

- [x] Yes — updated:
  - [x] `docs/render-ownership.md` — the screen-chrome section now names the paint
        hook as the owner, says the entry point draws no pixels, and states the
        layer-ordering rule for a screen that dims its stage
  - [x] `docs/ARCHITECTURE.md` — the sidebar row names `sidebar_paint_art` and the
        chrome binding instead of `draw_sidebar_overlays`
  - [x] `docs/design/specs/blind-select.md` — the sidebar texture is now attributed
        to the paint hook
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- The paint hook is a **container** hook, not a new node type: the sidebar root
  already owns the panel's rect, its layer and its children, so giving it the art
  adds nothing to the tree (the host node pool is unchanged) and no host can place
  the art anywhere but at the panel.
- The hook runs **before** the child scissor deliberately. The art is the panel's own
  box, not its contents; pushing the scissor first would clip the panel by its own
  (anim-offset) rect during the entry animation.
- The widget overlays are looked up in the panel's subtree (`ui_find_by_id`) rather
  than through the router: the hook is handed the panel and nothing else, and the
  spacers were built as its children. This also makes the module paintable in a
  standalone tree, which is the seam its own tests use.
- `golden.json`'s `sources` map did not name `src/ui/sidebar.c` for `booster` or
  `booster_hand`, although the commit that changed the sidebar moved the booster's
  pixels. Both now declare it, so the scoped gate can see them next time.
- **The fast pre-commit lane cannot run on this tree, for a reason that predates this
  branch:** semgrep's `no-unprovenanced-anim-constant` rule fails on
  `src/screen/endgame.c:42-43` (the #2453 outcome-wash colours carry `(#4F6367)`
  rather than `REF:`). The source commit therefore used the documented
  `PSP_LATRO_SKIP_FAST=1` escape; `check-chg-record`, `check-doc-index`,
  `check-context`, the conflict-marker check and `git clang-format --staged` were run
  by hand and pass. The violation is on `github/main` and is not this ticket's to
  fix — flagged here so the maintainer sees it rather than a silent skip.

## See Also

- [[docs/render-ownership.md|Render ownership]] — one owner per band, one owner per texture
- [[docs/design/specs/sidebar.md|Sidebar spec]] — the frame and zones
- [[docs/changes/CHG-2466-sidebar-frame.md|CHG-2466]] — the frame owner, the change before this one
- [[docs/changes/CHG-2311-chrome-owner.md|CHG-2311]] — the sign's one-owner guard, kept
- [[docs/adr/ADR-0004-router-scoped-node-lookup|ADR-0004]] — lookup, unchanged for scene consumers
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
