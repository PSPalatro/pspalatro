---
type: doc
status: done
area: project
tags: [parity, jokers]
---

# CHG-2404-drivers-license-baron

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-18 |
| Last updated | 2026-10-18 |
| Owner | build agent |

## Context

Two reference-parity gaps recorded — not guessed — during the #2308 joker-predicate
cross-check (#2404, parent #2310 R-4). Both are questions about the reference, not
classifier divergences, so #2308 left them open rather than changing a value it had not
verified:

1. **Driver's License** — `JP_DECK_HAS_ENHANCED` (`src/joker_predicates.c`) paid at
   `count >= 5`, and its `g_joker_types[]` row (`src/game_data.c`) was UNCOMMON with value 5
   and a description reading "at least 5".
2. **Baron** — the hand-written `JOKER_TYPE_BARON` path (`src/events_score.c`) read
   `card->rank == CARD_RANK_KING` and so paid X1.5 on a **Stone** King, where the
   classifier helpers (and the reference) pay nothing.

## Approach

Reference-verify both at balatrowiki.org, then correct the smallest set of lines.

- Driver's License (`/w/Driver%27s_License`): **Rare**, "X3 Mult if you have at least **16**
  Enhanced cards in your full deck", Buy Price **7** / Sell Price **3**, unlock = enhance 16
  cards. So `count >= 16`; rarity `JOKER_RARITY_RARE`; the localized line reads 16. The
  color/format tokens (`#c#…`, `#5…#-`) are preserved — only the digit changes to `#516#-`.
- The struct is `struct JokerType { type, name, value, rarity, enabled, u, v, hint_lines }`
  (`src/game_types.h:193`). Its single `value` field is the shop **buy** price — the shop
  shows it directly (`draw_ui.c:102`) and `game_util_get_joker_sell_price()` is
  `value / 2` (`src/util_shop.c:77`). So buy **7** is the correct value and yields the
  reference's sell **3**; there is no separate sell field to set.
- Baron (`/w/Baron`): "Each King held in hand gives X1.5 Mult", and Medusa (face cards
  turned Stone) is listed as an anti-synergy because a Stone card has no rank. The branch now
  routes through `game_util_is_card_rank()`, the helper that owns the Stone exclusion — the
  same convention #2308's fixed rank branches use.
- `g_joker_types` is wrapped in `// clang-format off` / `// clang-format on`
  (`src/game_data.c`). The table is hand-aligned reference data extracted in `4d696e10`
  and is not clang-format-clean — most rows exceed `ColumnLimit 120`, so clang-format
  reformats the whole initializer (to ~1368 lines) on any edit, and the changed-lines
  format gate would fail. The guard is the minimal fix: it keeps the table byte-identical
  (no unrelated churn) and confines the gate to code rather than data.

Behaviour change is limited to these two jokers; no other joker, cost, or table row moves.

## Tasks

- `src/joker_predicates.c`: `JP_DECK_HAS_ENHANCED` threshold 5 → 16
- `src/game_data.c`: Driver's License row → RARE, value 7, description "16"; `clang-format`
  guard around the extracted `g_joker_types` table
- `src/events_score.c`: Baron King check → `game_util_is_card_rank()`
- `docs/feature-parity.md`: move the two items from "open, not fixed" to fixed #2404
- `tests/unit/test_joker_parity_2308.c`: 15/16 boundary + Rare / buy-7 row
- `tests/unit/test_events_score.c`: real-coroutine Baron Stone-King case

## Verification

- [x] `make -C tests/unit run` green
- [x] `git clang-format --diff --commit github/main -- src/ tests/` clean
- [x] `make check-docs` green
- [x] Red → green recorded: `test_joker_parity_2308` reported 3 FAIL before the fix
      (15-enhancement boundary, RARE, buy 7); `test_events_score` aborted before the fix
      (`baron_held_king_score(CARD_ENHANCEMENT_STONE) == 8` — a Stone King scored 12)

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

- The Baron real-dispatcher test lives in `tests/unit/test_events_score.c`, not
  `test_joker_parity_2308.c`: Baron is a hand-written `events_score.c` branch reached only
  through the SCORE coroutine, and that suite already links the coroutine's full runtime
  (`game_state.c` + the save TUs). `JP2308_SRCS` does not carry `game_state.c`, so the
  coroutine cannot be driven from that file. Both suites still assert through real code —
  no rule is restated.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
