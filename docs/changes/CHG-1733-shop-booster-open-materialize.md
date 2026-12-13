---
type: change
status: active
area: project
tags: [chg, docs, anim, shop]
created: 2026-09-21
---

# CHG-1733-shop-booster-open-materialize

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

#1730 (CHG-1730, landed as 8d261a9f) rewrote `docs/design/specs/shop.md` §5 so every row names the
mechanism its call site implements. One sentence it wrote does not hold: the
`Shop → Booster Open (buy booster)` row ends *"The motion is section 4's shop item fly-in (0.4s,
60px slide-up, 6-frame stagger)"*.

`animation-timing.md` §4's **Shop item fly-in** (`docs/design/animation-timing.md:119`) is 0.4s
`ease_out_cubic`, a 6-frame per-card stagger and a 60px slide-up — and the only code that plays it is
the shop shelf's **own arrival** (`src/screen/shop.c:472-478`). The booster-open leg plays the #921
**materialize** instead. Two mechanisms, and the row claimed the wrong one — so a reader could not
tell which row the master's §4 row governs.

The same pass left two further rows naming a mechanism the port does not have: `Shop → Shop (Reroll)`
and `Shop → Shop (buy voucher)` both read "Shimmer + …". CHG-1730 recorded leaving them on the
grounds that "none of those claims contradict their call site"; that reason does not survive the
call-site read (below), so the rows are corrected here and that record's sentence is corrected with
them rather than left standing.

## Approach

The rule is #1730's: **reconcile the row against `animation-timing.md` §1/§4 *and* the call site that
implements the leg, cite the `file:line`, and leave a row alone when it already matches.** Docs only
— no `src/` change; the port is the authority and the satellite was the file out of date. Every code
claim below was read at the line given.

- **`Shop → Booster Open (buy booster)`** — the first half stands and is untouched: a same-stage
  `sub_stage` switch made from inside an event coroutine (`automated_event_open_booster()` →
  `game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_HAND)`,
  `src/events_actions_blind_booster.c:414`), so the #844 mask is skipped and nothing slides. The
  **motion** is the pack's rip-open, the #921 materialize: the pack pops (`BOOSTER_TEAR`,
  `src/events_actions_blind_booster.c:322`); the open remembers the pack's on-screen position
  (`g_game_state.shop.opened_booster.pack_x = bd->x`, `src/events_actions_blind_booster.c:338`) and
  the explode burns the pack away (`event_add_explode()`, `src/events_actions_blind_booster.c:366`;
  `EXPLODE_FRAMES` = 78 = 1.3s, the wait at `src/events_actions_blind_booster.c:373`); the contents
  then spawn **where the pack stood** — `src/game_shop.c:383-384` writes that pair into each card's
  `initial_*` **and** `final_*` — dissolve in over `BOOSTER_MATERIALIZE_FRAMES` = 54 frames
  (`src/game_shop.c:406`), and only afterwards glide out to the pick slots over a 10-tick
  `EVENT_ARRANGE_CARDS` (`src/events_actions_blind_booster.c:471-477`). The return is not a
  transition either: a direct `GAME_STAGE_BLINDS` + `GAME_SUBSTAGE_BLINDS_DEFAULT` write for tag
  boosters (`src/events_actions_blind_booster.c:543-544`) or
  `game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN)` for shop boosters
  (`src/events_actions_blind_booster.c:549`). None of it is a 60px slide-up with a 6-frame stagger.
- **New row: the fly-in now owns a row.** §4's Shop item fly-in is what the shop's contents do when
  the shelf is built: `ui_build_shop()` starts the clock (`g_shop_anim_frame = 0`,
  `src/screen/shop.c:1337`) and the one shelf draw loop slides every card in the row up from 60px
  below, `(_i * 6.0f)` frames of stagger per card index, 24 frames (0.4s) each, `ease_out_cubic`
  (`src/screen/shop.c:472-478`); the clock runs to frame 60 and then stops
  (`src/screen/shop.c:258-263`). It sits on the leg that actually reaches it — `Cash Out → Shop`,
  which is also the stage change that slides the pane — so the master and the satellite agree and the
  mechanism is no longer attributed to a leg that does not play it.
- **`Shop → Shop (Reroll)`** — corrected from "Shimmer + item swap" to what the code does: cut, with
  no motion and no replay of the fly-in. `game_input_update_shop_reroll()` plays `SFX_BUTTON` and
  calls `game_shop_reroll()` (`src/input/input_shop.c:81`), which re-rolls the singles in place
  (`game_shop_set_singles()`, `src/game_shop.c:855`). Nothing invalidates the screen: the only
  `ui_screen_invalidate(UI_SCREEN_SHOP)` callers are the three tag-booster returns
  (`src/input/input_game.c:281`, `src/game_items.c:469`,
  `src/events_actions_blind_booster.c:542`), and `cur_shop()` is `stage == GAME_STAGE_SHOP`
  (`src/ui/ui_screen.c:149-151`), so the router never rebuilds the shelf here. `g_shop_anim_frame` is
  still `-1` (`src/screen/shop.c:262`) and the new stock draws at its slot on the next frame. There
  is no shimmer to name: `COLOR_SHOP_SHIMMER`'s only use is the disabled marble overlay
  (`src/screen/shop.c:568`), and the reference's shimmer is the per-card edition sheen
  (`docs/animation-requirements.md:258`), which no reroll touches.
- **`Shop → Shop (buy voucher)`** — corrected from "Shimmer + voucher equip" to the redeem the
  port plays, in place: `game_shop_buy_voucher()` queues `AUTOMATED_EVENT_BUY_VOUCHER`
  (`src/game_shop.c:891`); the event kicks the card over 24 frames (`JUICE_DURATION_FRAMES`,
  `src/events_api.h:160`), adds a 0.6 vibration (`src/events_actions_shop_buy.c:623`), sprays a
  sparkle burst at the slot (`src/events_actions_shop_buy.c:628`), reveals the name + REDEEMED label
  per letter (`src/events_actions_shop_buy.c:639`) and re-arranges the row over 10 ticks
  (`src/events_actions_shop_buy.c:613`). No transition, no fly-in — and the check the card asked for
  is negative for this row too.

Left alone deliberately: `Cash Out → Shop` and `Shop → Next Blind (Next Round)` already match the
owner and their call sites (they are #1730's work), so the new fly-in row is an addition beside them
rather than a rewrite of them. The `See` line now points at the fly-in's own row instead of
promising the fly-in for the whole section.

## Tasks

- [x] Read `animation-timing.md` §4 and the shop-booster call sites (open, materialize, explode,
      emplace, return) rather than taking the card's or #1730's prose as given
- [x] Rewrite the `Shop → Booster Open` row onto the #921 materialize, `file:line` for each step
- [x] Give §4's Shop item fly-in the row that owns it, citing `src/screen/shop.c` and
      `g_shop_anim_frame`
- [x] Check the `Shop → Shop (Reroll)` / `(buy voucher)` rows against the code before attaching
      anything to them — negative for both (no screen rebuild), and both named a shimmer no call
      site has
- [x] Correct CHG-1730's "left alone" note, which named those two rows as not contradicting their
      call sites
- [x] Change record + `INDEX.md` row

## Verification

- **Documentation gates** (on the branch tree, after merging `github/main` @ a49701a8):
  `python3 scripts/check-doc-index.py` green — "118 document(s) reachable from docs/README.md, all
  marked, every link resolves, every backticked repo path resolves";
  `bash tests/unit/check_doc_index_selftest.sh` green (23 cases); `bash scripts/check-context.sh`
  green; `make check-docs` green; `bash scripts/check-chg-record.sh` green ("CHG-1733: filename, H1
  and INDEX row agree; id unique on github/main"). Every `file:line` this change adds was also read
  back at the line before landing.
- **`make test`**: green on the merged tree — exit 0, `check-test-targets: OK — 83 suites, every one
  wired`, "All suites passed". This branch changes no `src/` file, so for it `make test` is a
  **tree-soundness check**, not a verdict on the change: it asserts that the tree these specs
  describe still builds its suites and passes its fixture/consistency gates. Nothing is waived by
  saying so. (One earlier invocation of the same target on the same tree exited 2 with no `FAIL`
  line in its output and did not reproduce; sibling kanban worktrees run `make` on this host at the
  same time.)
- **PSP build / `make pre-merge-check`**: not run — no `src/` file is touched, so there is nothing
  for it to judge, and this record claims no build.
- **NOT verified here**: any runtime claim. Every mechanism above is read from the call site named
  beside it; no emulator witness of the fly-in, the materialize or the redeem was taken.

## Context sync

- [x] Yes — `docs/design/animation-timing.md` §4 stays the owner of the fly-in's numbers and is
      **unchanged** here (this change brings the satellite into line with it); the satellite file
      corrected is `docs/design/specs/shop.md` §5, and `docs/changes/CHG-1730-satellite-transition-tables.md`'s
      "left alone" note is corrected where it named the two shimmer rows.

## Notes

- **Why the two shimmer rows were in scope.** The card asked for them to be checked before attaching
  the fly-in to them, and the check came back negative for the fly-in — but it also showed neither
  leg has a shimmer at all, so the phrase was a mechanism claim with no call site, the same class of
  defect this lane exists to repair. Leaving them would have kept CHG-1730's "none of those claims
  contradict their call site" standing as a *verified* statement about two unverified rows.
- **The materialize is one mechanism, not two.** `game_init_booster_items()` gives the Arcana and
  Spectral packs (`SHOP_BOOSTER_HAND`) the pack-position spawn; Standard/Celestial/Buffoon keep the
  slot-position spawn (`src/game_shop.c:374-389`) because their pick row is drawn by the UI tree,
  which re-syncs positions each frame. The row describes the pack-position case, which is the one
  the `SHOP_BOOSTER_HAND` sub_stage switch at `src/events_actions_blind_booster.c:414` is on.
- **The card's own description of the draw path was wrong, and is not repeated.** The brief said the
  card drawn from the deck "spawns at the same point and glides out to its slot"; `game_draw_card_into_hand()`
  spawns it at the deck pile (`DRAW_DECK_X`/`DRAW_DECK_Y`, `src/game.c:203-216`, PSP-170) and the
  10-tick `EVENT_ARRANGE_CARDS` at `src/events_actions_blind_booster.c:437` glides it to the hand. The
  pack-position spawn belongs to the booster **items**, not to the hand draw.
- **`ingame.md`'s two in-game rows** were left alone here for the same reason CHG-1730 left them:
  they name effects §4 owns and their call sites agree with them. This change is about the row that
  claimed a mechanism it does not play.

## See Also

- [[docs/design/animation-timing|Animation Timing Spec]]
- [[docs/design/specs/shop|Shop Spec]]
- [[docs/changes/CHG-1730-satellite-transition-tables|CHG-1730 — the satellite transition tables]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
