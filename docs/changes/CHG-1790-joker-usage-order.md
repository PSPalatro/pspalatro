# CHG-1790-joker-usage-order

| Field | Value |
|-------|-------|
| Created | 2026-09-22 |
| Last updated | 2026-09-22 |
| Owner | build agent |

## Context

#1790: the usage recorder drops the reference's `order` field and defers
saves — confirm covered or fix.

## Verdict

WORKING AS INTENDED. No code changed.

## Evidence

- `order`: scripted check of all 150 jokers — every port enum index
  equals reference `order − 1` (verified against the local reference
  copy, tolerating vanilla key typos like `gluttenous` and shortened
  keys like `j_jolly`). The collection iterates by enum, so display
  order already matches the reference. The field would be redundant
  data; its absence is correct, not a gap.
- Deferred save: recording happens at round-clear (`events_score.c:1862`,
  same point as reference `end_round`), and syncs fire at the round-end
  win/loss paths, mid-scoring, and save-on-exit (#1066). The crash window
  is bounded to the current round's bumps on unclean power loss — an
  acceptable trade against Memory Stick write cost/wear for per-round
  immediate saves. Wins/losses were already confirmed covered by
  siblings (`stats_record_joker_win` + sticker tally).
