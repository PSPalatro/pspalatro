# CHG-1692-spec-orange-drift

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |
| Issue | #1692 |

## Context

#1690 fixed `COLOR_BACK_ORANGE` and guarded the value side, but 10 rows across
6 spec files still quoted the dead word `0xFFFF8844` — and no `0xFFFF8844`
remains anywhere in `src/`, so every row disagreed with the code.

## Approach

Docs-only. Per-row resolution against `src/colors.h` on `github/main`
(`50f2af45`), never a sweep-replace:

- 3 `BACK_ORANGE` mirrors (settings-modal:153, collection-menu:220,
  stats-modal:159) → `0xFF4488FF`, matching the fixed constant.
- 3 `OPTIONS_ORANGE` rows (menu-revamp-spec:64,113; joker-grid:157,211) →
  `0xFF007DD9`, the constant's actual word (`colors.h:104`, renders `#D97D00`).
- 2 cashout raw-hex rows (cashout.md:135,198) → `0xFF4488FF`: the breakdown
  lines now pack raw `0xFF4488FF` (`ui_cashout.c`, the STAKE_ORANGE word).
  Renaming them to the constant is M20's call, not this issue's.
- 1 high-scores row (:143) → `COLOR_STAKE_ORANGE` | `0xFF4488FF`: Best
  Round/Ante/Total all pass `COLOR_STAKE_ORANGE` (`ui_high_scores.c:143-148`);
  `COLOR_ORANGE` exists nowhere in `src/`.

Out of scope, observed while here: high-scores' "Most Money"
`COLOR_MONEY_YELLOW` row vs code's `COLOR_GAME_MONEY`, and Best Hand
`0xFFCC4444` vs `COLOR_BLIND_RED`'s word — same drift family, different words,
separate decisions.

## Verification

- `git grep FFFF8844 -- docs/design/` → empty.
- Cross-check: every newly quoted word appears verbatim in `src/colors.h`
  (scripted against `git show HEAD:src/colors.h`, zero misses).
- `bash scripts/check-chg-record.sh` → pass (below).
- No code touched: `make test` unaffected; the commit lane's fast checks are
  the gate.

## Context sync

- [x] No — change is internal, no context update needed
