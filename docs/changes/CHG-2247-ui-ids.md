---
type: doc
status: done
area: project
tags: [chg, ui, ids, 2247]
---

# CHG-2247-ui-ids

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

#2247: the port lays out in one place and renders in another. The UI tree owns
positions (`ui_layout` computes rects); direct-draw loops own pixels
(`game_draw_item_cards`, `draw_sidebar_widget_overlays`). The join between them was
45 `ui_find_by_id` calls against 48 `ui_set_id` declarations, all bare integer
literals — and every call site reads `if (!slot) continue;`, so a renumbered node
or an id the layout never set draws NOTHING and reports NOTHING. That silent-miss
shape is the mechanism behind the visual symptoms in #2243, #2245 and #2246.

## Approach

Phase 1 of the #2247 plan: name every id, change no behavior.

- New `src/ui/ui_ids.h`: one named constant (or `BASE`+helper macro) per id,
  grouped by owning screen. Arithmetic joins (`200+i`, `1000+blind_idx`) get range
  helpers (`UI_ID_JOKER_SLOT(i)`, `UI_ID_BLIND_CARD(b)`) so declaration and lookup
  spell the same expression. Defects the inventory surfaced are recorded in the
  header as comments, not fixed — naming makes them greppable.
- All 7 consuming `.c` files converted to the names (blinds, ingame, shop,
  sidebar, ui_cashout, input_game, events_actions_blind_booster).
- Loud-on-miss diagnostic: `ui_find_by_id` logs `[QA_IDMISS] id=%d` via
  `qa_log_line` under `PSP_LATRO_QA_INPUT` only — release builds pay nothing, and
  the first QA run after this change reads the miss log instead of guessing.

Deliberately NOT in this change: declaring the never-declared ids (3000/3010,
1100+i), removing the dead ones (1010, 420/421), or unifying the shop/ingame
200/201 overlap. Those are behavior changes belonging to the #2243/#2245/#2246
follow-ups; this change is a rename plus a log line.

## Tasks

- Inventoried all 93 join sites (45 find / 48 set) plus implicit ranges
  81-84, 200-205, 430-431, 500-525, 1000-1200, 3000-3010
- Created `src/ui/ui_ids.h` with named constants + range helpers
- Replaced all bare literals in the 7 consuming files (incl. true rail mapping
  read off input_game.c:15-24 — SORT_RANK->81, SORT_SUIT->82, PLAY->83, DISCARD->84)
- Added `[QA_IDMISS]` logging to `ui_find_by_id` (QA builds only)
- Added missing `#include "ui/ui_ids.h"` to events_actions_blind_booster.c
  (found via `make test`: unity build had masked it — see Notes)
- Ran `make test`, both-variant builds, scoped goldens; wrote this record

## Verification

- [x] Build passes — `make -j8 EBOOT.PBP` rc=0, zero errors, both normal and
  `PSP_LATRO_QA_INPUT=1` variants
- [x] Tests pass — `make test` rc=0: 85/85 host tests, 67/67 checks, 8/8 checks,
  seal pipeline passed
- [x] Visual verification — 9/9 scoped goldens PASS, all #2247-affected screens at
  0 px over tolerance: blinds, ingame, shop, cashout (plus menu, title,
  run_setup, settings, credits). Full 25/25 sweep NOT completed: killed at 9/25
  green with zero failures at the owner's direction — the 25/25 was this plan's
  Phase-1 acceptance line, not a repo gate (neither `pre-merge-check.sh` nor CI
  runs goldens; both point at `make test` + `make golden-test` run separately).
  Whether the full sweep stays the landing standard is owned by #2262.

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- **Unity-build masking (lesson).** The `events_actions_blind_booster.c` include
  was missed because `src/main.c` includes every `.c` in one TU: `blinds.c`'s
  earlier `#include "ui/ui_ids.h"` defined the macro before the booster's text,
  so the PSP build passed clean while all 7 host-test targets failed with
  `call to undeclared function 'UI_ID_BLIND_CARD'`. "PSP builds clean" is not
  evidence a file is self-contained. Guard used: every file matching
  `UI_ID_[A-Z]` (minus `UI_ID_HASH` internals) must include `ui/ui_ids.h`.
- **QA miss-log first read** (run_arc_shop_exit case): 1100-1102/1111-1112/1082/
  1092/3000/3010 miss every frame. Cross-checked: 1082/1092/1112 are boss-card
  ids probed on non-boss cards (declared only for `blind_idx == GAME_BLIND_BOSS`
  — expected misses, i.e. probing-for-optional-node); 3000/3010 (reroll) and
  1100+i (skull) are never declared anywhere — real silent misses, fixes deferred
  to the visual follow-ups.
- **Shop 200/201 vs ingame 200/201.** Same numbers, different screens, named
  `UI_ID_SHOP_BOX*` vs `UI_ID_JOKER_SLOT*`. Inert today (id hash assumes one
  active screen); unifying numeric ranges is a follow-up, not this rename.
- **Rail mapping correction.** The first pass mislabeled 81-84 (DECK/RANK/SUIT/
  DISCARD); the true mapping read off input_game.c + ingame.c is
  SORT_RANK->81, SORT_SUIT->82, PLAY->83, DISCARD->84. The header documents it.
- Follow-ups: #2243/#2245/#2246 (declare or remove the dead ids), #2262 (tiered
  golden gate), diagrams README still shows the seam fully open — update it when
  the visual follow-ups land, not here.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
