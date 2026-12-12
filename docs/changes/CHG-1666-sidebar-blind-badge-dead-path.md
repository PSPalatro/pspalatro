---
type: change
status: archived
area: project
tags: [chg, sidebar,blind,badge,dead,path]
created: |
---

# CHG-1666-sidebar-blind-badge-dead-path

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |
| Issue | #1666 |

## Context

The in-game sidebar never draws the current blind's chip, and the code that was supposed to is
unreachable. `draw_blind_chip_badge()` (`src/draw_gameplay.c`, called from `draw_screen_chrome()`)
looked the badge up as `ui_find_by_id(root, 525)`, and **no builder in `src/` creates id 525**:

    git grep -n '\b525\b' src/     # -> the lookup itself, and a comment naming it

The id is a fossil of the pre-ZSTACK sidebar: `5e409cc7` ("blind icons", #206) set
`ui_set_id(bi, 525)` on a `ui_image(-1, 0, 0, 16, 16, 20, 20)` whose `userdata` was 2, i.e. one node
served *both* the blind badge and the score row's glyph. The per-variant sidebar builders were then
replaced by the single ZSTACK builder rebuilt in `ui_build_sidebar()` — `7ebb83a0`, `81506823` and
`e3c54390` each remove `ui_set_id` lines, the last of them ("unified render paths", #776) removing this
node's — which kept the userdata walk and dropped the ids. The lookup survived the node; on every frame
since it returned NULL and the badge was never drawn.

`#1642` then made the surviving node (ud 2) the run's **stake** sprite from the chips atlas, which is
what the reference draws there (`get_stake_sprite()`, `misc_functions.lua:1819-1822`). The two sprites
the reference keeps separate — the stake chip on the dollars row, the blind's chip in the badge — are
one node in this port, so the badge has none.

That is also why the `#1548` kick (the pre-play boss warning's `juice_up(0.05, 0.02)`, `game.lua:2516`)
rides the score row's node: its reference target is the badge sprite, which no port node draws. The
comment at `src/ui/sidebar.c`'s `SIDEBAR_BLIND_CHIP_JUICE_AMOUNT` recorded that rather than fixing it,
and `tests/unit/test_ingame_screen.c` pinned the kick's mechanics against ud 2.

## Approach

**The decision: remove the unreachable draw path and keep the record; do not give the badge a node in
the current header.** The card left two options open and this is the one the reference supports.

### What the reference's badge actually is

`G.GAME.blind.children.animatedSprite` (`blind.lua:17`), created as
`AnimatedSprite(..., G.ANIMATION_ATLAS['blind_chips'], G.P_BLINDS.bl_small.pos)` — BlindChips.png, the
atlas this port loads as `TEX_BLIND_CHIPS` with `g_blind_chips_tex_coords[3]` keyed by blind. The
badge is therefore the *blind chip*, as the audit guessed, but it is not drawn where the audit looked.

It is placed by `create_UIBox_HUD_blind()` (`functions/UI_definitions.lua:1200-1235`): a black box
(`minw = 4.5` units) with a name row and a black objectives box, and inside that box
`{n=G.UIT.O, config={object = G.GAME.blind, draw_layer = 1}}` (`:1222`) — the blind object, whose
draw is that sprite. `G.GAME.blind:change_dim(1.5, 1.5)` (`:1203`) sizes it. The box is a *separate*
`UIBox` bonded to the sidebar's `row_blind` (`game.lua:2390-2392`), and `row_blind` itself is an
**empty row** — `{id = 'row_blind', minw = 1, minh = 3.75}` (`UI_definitions.lua:1395`) — a slot the
HUD reserves and the badge box fills.

### Why a node cannot simply be created

This port's sidebar has no such box. Its in-game header (zone 1, `y 8-58`) is a text-only compression
of it: the blind name (ud 3) and a merged "Score at least N" line (ud 4). Two measurements bound what
could be added there:

- **The sprite's size.** 1.5 units at the port's own mapping of that atlas — its blind-select card
  draws the same sprite (`blind_chip_choice.animation`, 1.4 units) in a 34px slot
  (`card_slot(chip, 33, 60, 34, 34)`, `src/screen/blinds.c:225-234`) — is ~36px, a quarter of the
  sidebar's 126px width and 70% of zone 1's 50px height.
- **The free space.** In the committed `tests/integration/golden/ingame_frame_120.raw`, zone 1's
  target line is red pixels at x 9-112 and y 28-38: 104 of the header's 118px, with the name line
  centred above it. A 36px sprite beside that text re-flows the header, which is a different change
  from "wire up a node".

The spec's own coordinate for it — `docs/design/specs/sidebar.md` §3, "Chip icon | 10 | 90 | 30 | 100"
— is not a free slot either: it is the *unimplemented* box's coordinate. y=90 is inside zone 2's score
capsule (`y 80-98`), where the "Round score" label and the score value live. That table is also
internally inconsistent (the "Blind badge bg" row carries a height of 88 where the rows below it carry
y-max values), so it cannot place a node even if the box existed.

### What was done

- `draw_blind_chip_badge()` and its call are deleted, with a comment where the function was naming the
  id, the history, and the reference reading — so the gap is visible as a gap instead of reading as a
  wired-up badge that happens to draw nothing. `draw_screen_chrome()` is now
  `overlays + sign`.
- The `#1548` block in `src/ui/sidebar.c` records the outcome: no port node maps to the reference's
  juice target, the kick stays on ud 2 (the nearest drawn sidebar sprite) exactly as before, and the
  HUD_blind box is a header change of its own. The kick's mechanics and its assertion are untouched —
  a change that moves a kick to a node it does not have would be the same mistake in the other
  direction.
- The stale carrier of the same claim in `docs/design/specs/ingame.md` §4 ("blind chip=`525`", next to
  "score label=`500`", neither of which any builder sets) is corrected to the ids the sidebar really
  sets, and `docs/audit/WIDGETS-1635.md` C2 gains the follow-up note that closes its own
  `TEX_BLIND_CHIPS` sentence.
- `tests/unit/test_stubs.c`'s weak `ui_find_by_id` stub stays (the input-matrix suite links
  `src/input/input_game.c` without `ui.c`); only the comment that named the removed caller changed.

### Not drawn: the frames do not move

The deleted path never drew a pixel, so no golden can change. That is the verification below rather
than an assertion: the sweep compares byte-for-byte, and the pristine-main control says which residue
was already there.

## Tasks

- [x] Delete the unreachable badge draw path and its call
- [x] Record the reference reading at the site and in the `#1548` block
- [x] Correct the stale node-id claim in `docs/design/specs/ingame.md` and the audit's C2
- [x] Update the stub comment that named the removed caller
- [x] Verify the goldens are unchanged against a pristine `github/main` control

## Verification

- [x] Build passes — `make test` (all suites + gates) rc=0 on the merged tree, `make check-dev-build` rc=0
- [x] Tests pass — the four suites that link the touched files (`test_draw_gameplay`, `test_input_matrix`,
  `test_sidebar`, `test_ingame_screen`) pass, and the merged tree's `make test` reports "All suites passed"
  (82 unit binaries) with rc=0
- [x] Visual verification — `make golden-sweep` over every screen that declares `src/draw_gameplay.c` or
  `src/ui/sidebar.c`, with a pristine `github/main` control on the same host

**The frames do not move.** `make golden-sweep --screens "blinds:1 ingame:2 shop:3 cashout:7 runinfo:8"`
against the deployed runtime (`~/.config/ppsspp/PSP/GAME/PSPalatro-verify-main`), run twice: once on this
branch (tip `88bf18ad`) and once in a pristine worktree of `github/main` (`47dbb637`, the merge this
branch carries). Identical numbers, screen for screen:

| screen | branch (`88bf18ad`) | control (`47dbb637`) | verdict |
|---|---|---|---|
| blinds | 214 px over tolerance | 214 px | PASS both — residue is main's |
| ingame | 214 px | 214 px | PASS both — residue is main's |
| cashout | 214 px | 214 px | PASS both — residue is main's |
| runinfo | 0 px | 0 px | PASS both — byte-identical to the golden |
| shop | 922 px (both attempts) | 922 px (both attempts) | FAIL on main too — the stale `shop` golden of #1642's record, grown from 724 px by the same drift the three above carry |

The `shop` failure is the pre-existing one: #1642 left that golden un-recorded on purpose (it is stale on
`main`), and this change does not draw in the shop frame either — the control reproduces the failure
without this branch. `runinfo`'s 0 px is the tightest case (its golden was recorded at `e3a364bc`), and a
`cmp` of the two trees' captures is byte-identical, sha256 `67e72c2615f5c2f3…` — the committed golden's own.

**A byte-level control on a residue screen.** For `blinds`, whose 214 px is the residue the three screens
share, the two trees' captured frames are byte-identical — `cmp` clean, sha256
`86117deeb5385924b6…` from both — while both differ from the committed golden by the same 214 px. The
frames the sweep compared are therefore the same frames, and the residue is the goldens' age, not
anything this branch draws. `tests/unit/check_golden_fixtures.py` names it: two commits since those three
anchors touch the sidebar — `ed677a14` and `f08f333b` (#1636, "text alignment — auto-size buttons, widen
sidebar boxes"), a change that moves a sidebar frame by construction — while `runinfo`, whose golden was
recorded after it, reads 0 px. Nothing here is re-recorded: the three goldens are stale on `main` for a
reason this change does not touch, and re-recording them would fold that drift into this diff.

**Gates.** `scripts/check-chg-record.sh` (1 record, 1 row, id unique on `github/main`),
`python3 scripts/check-doc-index.py` (91 documents, every link resolves), `python3
scripts/check-test-reachability.py` (no module lost reachability), and `git clang-format --diff --commit
$(git merge-base github/main HEAD)` (no changes) all pass.

**One flake, measured rather than assumed.** The first `make test` on this tree failed
`check-pre-push-hook` alone — "the hook cost 1315ms … budget 1000ms" — while the same case, run
standalone minutes later, reports "the hook costs 269ms on a docs-only push". That is the known
load-sensitive timing case (#1639's lane, which does not build or run a suite); the suite/gate run
recorded above is the second attempt on the merged tree with rc=0.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- The suite that `#1548`/`#1642` left red on `main` (`test_text_fit`'s three button `min_w`
  assertions, #1660/#1664) is unrelated; the numbers below say whether it is the only red line.
- The follow-up this record names but does not do: building `create_UIBox_HUD_blind()`'s box in zone 1
  (name row, the 36px badge, "Score at least" / target / reward as the reference splits them) would
  give the `#1548` kick the sprite the reference names and the sidebar the badge the reference draws.
  It is a header layout change — the card that carried this one scoped it out.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
