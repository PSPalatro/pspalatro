---
type: change
status: archived
area: project
tags: [chg, full,deck,compaction]
created: |
---

# CHG-1060-full-deck-compaction

| Field | Value |
|-------|-------|
| Created | 2026-08-15 |
| Last updated | 2026-08-15 |
| Owner | <agent> |
## Context

v1.6 research audit (PSP-26/#1054). Deep-risk finding: `full_deck` can end up
with a NULL/stale pointer when a crafted save (or single-bit corruption that
still passes the trivial XOR checksum) has an invalid card entry.

Evidence (`src/save_run.c`, `game_load_run()`):

- Per-entry validation `continue`s on out-of-range rank/suit/enhancement/
  edition/seal, then `full_deck.cards[i] = &all_cards.cards[i]` used the
  **file slot** index `i` while `card_count` counted only **valid** entries.
- A save whose first card entry is invalid leaves `full_deck.cards[0]`
  NULL/stale while `card_count` counts the later valid entries. Consumers
  iterating `[0, card_count)` — deck peek, `game_util_copy_deck`
  (`events_score.c:1592`) — dereference the NULL/stale pointer.
- The XOR checksum (`save.c:59-64`) protects against accidental corruption,
  not crafted files.

## Approach

Build `full_deck` from a compacted copy: append only valid entries to both
`all_cards` and `full_deck` at the same (compacted) write index, so every
slot in `[0, card_count)` is a real, valid card. A separate `write_idx`
advances only on accepted entries instead of using the file slot index `i`.

- Invalid entries are still skipped (enum-range check unchanged).
- `all_cards.cards[k]` and `full_deck.cards[k]` stay index-aligned for every
  `k < card_count` — the invariant consumers rely on.
- The save writer already serialises `all_cards.cards[0..card_count)`, so a
  subsequently-saved run is automatically compacted and re-loads cleanly.

## Verification

- `tests/unit/test_save_load.c` — new #1060 section: crafted save with an
  invalid **first** card entry, and one with an invalid **middle** entry,
  both followed by valid entries. Asserts load succeeds, `card_count` matches
  valid entries, `full_deck.cards[k]` non-NULL + aligned with `all_cards` for
  all `k < card_count`, card fields preserved in order, and
  `game_util_copy_deck` over the loaded deck doesn't deref a hole.
- Old code aborts this test (assert fails on the NULL hole); fixed code
  passes.
- `make test` — all host unit suites pass (incl. `test_save_load`).
- `PSP_LATRO_SKIP_CPPCHECK=1 make pre-merge-check` — clean build + all tests
  pass.

## Files

- `src/save_run.c` — compacted write index in the v6+ card-load block.
- `tests/unit/test_save_load.c` — `test_full_deck_compaction()` (#1060).

## Context sync

- [x] No — change is internal, no context update needed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
