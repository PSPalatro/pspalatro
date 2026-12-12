---
type: change
status: archived
area: project
tags: [chg, sidebar,stake,chip]
created: |
---

# CHG-1642-sidebar-stake-chip

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |
| Issue | #1642 |

## Context

The sidebar's score row drew a blank tinted square where the spec has a chip glyph: `ui_image(-1, 0, 0, 16, 16, 20, 20)`
in `ui_build_sidebar()` creates a `UI_IMAGE` with **no texture**, so `ui_draw_leaf()` takes its
`UI_IMAGE && texture < 0` branch — `graphics_draw_rounded_solid_quad()`, a plain square — and the
node rendered as a hard-cornered 10x10 rectangle at world (62,84) in whatever tint
`ui_update_sidebar_data()` wrote (`COLOR_TEXT_DIM` grey, `COLOR_SIDEBAR_CHIP_GOLD`, or
`COLOR_SIDEBAR_CHIP_RED`, i.e. tracking the blind).

Measured on the committed `tests/integration/golden/blinds_frame_120.raw`: y 84-93, x 62-71 is a
uniform `#c8a163` block (gold, that frame's blind), immediately after the label text — the `ud == 2`
node, not a glyph.

Found and filed as **C2** of `docs/audit/WIDGETS-1635.md` (PR #1640), which recorded rather than
resolved the disagreement with `docs/design/specs/sidebar.md` §2 zone 2, because the spec and the port
disagree on **both** geometry (spec: 8x8 at x=90-98, y=84-92; port: 10x10 at 62,84) and tint (spec:
a *white* chip glyph; port: per-blind grey/gold/red). Its recommendation — "give the chip node
`TEX_BLIND_CHIPS` … **Confirm against the reference which of geometry and tint is wanted**" — was
conditional on a reading of the reference that had not been done.

## Approach

The reference settles both halves, and the answer is a third thing neither the port nor the audit's
recommendation named: **the glyph is the run's *stake* sprite, from a different atlas.**

### The atlas: chips.png, not BlindChips.png

The row is `contents.dollars_chips` (`functions/ui_definitions.lua:1357-1370`): two label lines
(`k_round` + `k_lower_score` = "Round / score") and one `G.UIT.C` holding the sprite then
`G.GAME.chips_text` — the running round score. The sprite is

```lua
local stake_sprite = get_stake_sprite(G.GAME.stake or 1, 0.5)   -- UI_definitions.lua:1266
```

and `get_stake_sprite()` (`functions/misc_functions.lua:1819-1822`) is

```lua
Sprite(0, 0, _scale, _scale, G.ASSET_ATLAS["chips"], G.P_CENTER_POOLS.Stake[_stake].pos)
```

— cell `stake` of the **chips** atlas (`chips.png`, `px=29,py=29`, game.lua:991 loads the *blind*
atlas as `"blind_chips"` from BlindChips.png; the two are distinct). In this port that atlas is
`TEX_CHIPS` with `g_chips_tex_coords[8]`, already indexed by stake through
`g_stake_chip_tex_index[STAKE_COUNT]` (`src/game_data.c`) — the same table the run setup's stake
carousel draws with. So the audit's `TEX_BLIND_CHIPS` would have drawn the wrong sprite: a blind chip
is what the *blind badge* carries, not what this row carries.

### The tint: none

The reference passes no colour to that sprite, and chips.png's cells are already coloured (white, red,
green, blue, black, purple, orange, gold — verified in `assets/originals/textures/chips.png`: cell
centres `#EBF6F8`, `#FD5F55`, `#55A383`, `#009CFD`, …). The node therefore draws untinted (white).
That is also why the spec records an **8x8 white** glyph: `stake_white` is `G.GAME.stake = 1` and its
cell is white. The per-blind grey/gold/red tint is retired — it belonged to a blind chip this row does
not have, and multiplying it over pre-coloured art would have darkened it.

### The geometry: the spec's box

8x8 at x=90, y=84 (`docs/design/specs/sidebar.md` §2 zone 2's telemetry box, `box_score_telemetry`),
immediately left of the value at x=100-118, which is the reference's `[sprite][space][value]` order
inside one capsule and matches the spec's "the number expands leftward toward chip icon".

### Shape of the change

The node stays where it is in the tree (ud 2, written by `ui_update_sidebar_data()`) rather than moving
to the sidebar's overlay pass: the #1548 boss-warning kick rides this node's `anim_scale`, and the
shop still hides it (no blind badge there). Texture, sub-rect, tint and rect are all written in the
update walk, so the frame is right whatever order the atlas handle and the tree were built in, and
`texture < 0` (the atlas failed to load) still falls back to the leaf's solid quad rather than to
nothing. `CHIP_TEX_SIZE` (29) moves from a file-local define in `src/ui/ui_run_setup.c` into
`src/externs.h` beside `g_chips_tex_coords`, since the sidebar is now its second caller.

### The one thing left on the wrong node

The reference's *juice* target is the blind's own sprite — `G.GAME.blind.children.animatedSprite`
(`game.lua:2516`, the sprite drawn in the sidebar's blind row), not the stake chip. This port has no
node for it: `draw_blind_chip_badge()` (`src/draw_gameplay.c:834`) looks up id **525** and
`git grep -n '\b525\b' src/` finds no creator anywhere, so the badge is never drawn — and the kick has
only the score row's glyph to ride. Written down at the kick's definition; carded as a follow-up rather
than fixed here, because moving it means giving that badge node a draw path that honours `anim_scale`.

## Tasks

- [x] Wire the node to `TEX_CHIPS` at the run's stake cell, untinted, at the spec's 8x8 box
- [x] Share `CHIP_TEX_SIZE` instead of a second copy of 29
- [x] Host assertion for all four halves (`tests/unit/test_sidebar.c`)
- [x] Re-record the goldens whose frames the row appears in
- [x] Record the resolution in the audit that filed it

## Verification

**The assertion has teeth.** One case, four mutants, each built after `make -C tests/unit clean`, and
each dying at the assertion that names its half:

| Mutation | Result |
|---|---|
| `n->texture = g_tex_handles[TEX_CHIPS]` → `-1` | aborts (134) — `chip->texture == 42`, test_sidebar.c:444 |
| `int ci = sidebar_stake_chip_tex_index()` → `0` | aborts (134) — `chip->uv[0] == g_chips_tex_coords[g_stake_chip_tex_index[1]].x`, :445 |
| `n->x = 90; n->w = 8` → `62; 10` | aborts (134) — `chip->x == 90.0f && chip->y == 84.0f`, :452 |
| `n->color = COLOR_WHITE` → the per-blind tint | aborts (134) — `chip->color == COLOR_WHITE`, :449 |
| restored | the case passes, and no `UI NODE POOL EXHAUSTED` |

The case builds its own tree, so it releases it with `ui_tree_destroy(&root)`: the suite's 384-node
pool is what killed the last case that did not (the note above `text_effect_node`).

**The goldens.** `src/ui/sidebar.c` is a declared source of five committed frames. The three that draw
this row were re-recorded in this worktree against the deployed runtime
(`~/.config/ppsspp/PSP/GAME/PSPalatro-verify-main`), anchored at this change's commit
`v0.14.2-1020-ge1809bcd`:

| screen | sha256 | the row's own difference |
|---|---|---|
| blinds | `dbeb7bf6…` → `4cd2e78b…` | 100 px gone (x 62-71, y 84-93), 46 px new (x 90-97, y 84-91) |
| ingame | `d029c8ba…` → `f59130e1…` | same two blocks (102 px / 46 px) |
| cashout | `f1f05f70…` → `53e49376…` | same two blocks |

`make golden-sweep --screens "blinds:1 ingame:2 cashout:7 shop:3 runinfo:8"` reports
**PASS blinds / ingame / cashout (0 px over tolerance)** — each new anchor reproduces — **PASS runinfo
(0 px)**, and `FAIL shop (724 px)`. The control says what that 724 px is:

| comparison | differing pixels |
|---|---|
| committed `shop_frame_120.raw` vs a capture from a **pristine `github/main`** worktree (`dba1fff2`) | **724** (600 of them the shop-item art at x 131-151 and x 216-237, y 124-161) |
| that pristine capture vs this branch's shop capture | **0** |
| committed `blinds_frame_120.raw` vs the pristine capture | 354 (the blind cards' text line at y 23-24, plus 68 small text clusters) |
| that pristine capture vs this branch's new blinds golden | **146 — exactly two clusters**: the retired square and the new glyph |

So the shop golden is **stale on `main`**, in the same way blinds/ingame were (their anchors were
`v0.14.2-576-gc18ae419`, ~450 commits behind), and this change draws nothing in the shop frame at all
— the node is hidden there and no other node's field is written, which the byte-identical capture
confirms. The shop frame is left alone deliberately: it is the one screen here this change does not
draw in, and re-recording it would fold an unrelated drift into this diff. The blinds control is the
other half of the same coin: of that frame's 500-px committed-vs-new difference, 354 px are drift that
already existed on `main` and 146 px are this row.

**Gates** on this branch: `make test` (all suites + corpus gates; the golden-fixture checker is the one
red line here and it is the anchor check, see below), `make check-dev-build` (the per-file build — this
file is unity-built, so that is the build a missing include fails in), and `git clang-format --diff`
clean. `scripts/check-chg-record.sh` and `scripts/check-doc-index.py` both pass.

`check_golden_fixtures.py` reports the three re-recorded anchors (`e1809bcd`) as "NOT an ancestor of
`github/main`" while this branch is unmerged — the deliberate trade recorded above: the frames are
anchored on the commit whose tree produced them, and that commit joins the integration line when the
PR is merged with `--merge` (a squash would leave them unreachable). The check is green on the merged
tree, where the same three anchors read `0 commits behind`.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- **A rival fix for this issue landed on `main` while this branch was in flight**: `ed677a14`
  ("wire blind chip texture to sidebar node (#1642)", PR #1659) — the audit's guessed shape, i.e. the
  node wired to `TEX_BLIND_CHIPS` with the per-blind tint kept and the node left at (62,84) 10x10,
  guarded by `#ifndef HOST_TEST`, with no test, no golden and no CHG record. The merge conflicted on
  `src/ui/sidebar.c`; the resolution keeps this form (the reference's stake sprite, untinted, at the
  spec's box) and names `ed677a14` in the comment where the supersession happens. #1642 was still
  OPEN and unleased throughout, so the claim guard had nothing to refuse.
- `docs/audit/WIDGETS-1635.md`'s C2 now points at this record and names the atlas correction, so the
  inventory does not re-file a resolved finding.
- The spec's §7 baked/runtime table claims the chip glyph is "baked in the SVG (zone 2)". It is not:
  the recorded frame has no white glyph at x 90-98 before this change (the region is the score box's
  dark teal, `374747`, with the white pixels at x 104-110 belonging to the value "0"). The spec's §2
  row — "Icon asset: x=90-98, y=84-92 — 8x8 white chip glyph" — is the one that describes what is now
  drawn; §7's parenthetical is left as-is rather than edited from a code lane.
- The three re-recorded anchors (`e1809bcd`) are branch commits until the PR merges, so
  `check_golden_fixtures.py` reads them as "NOT an ancestor of `github/main`" on the branch and the
  golden-fixture gate is red with it; both the shop and the anchor question are the same trade, written
  down rather than left to read as a regression.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
