---
type: doc
status: done
area: project
tags: [stats, rng, audio]
---

# CHG-2724-stats-rand-align

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

Three findings from the wider warning pass:

- **#2724** — Stats "Best Hand" built `"%s  %.0f"` into `char[32]`; `high_score_hand` is a
  `double` because scores reach e30 (#852), so rows above ~1e20 truncated the number.
- **#2725** — `game_util_rand` and its cosmetic/wheel twins computed `range = max + 1 - min` as
  `uint32_t`; an empty range (`max < min`, often written `count - 1`) is `range == 0` → modulo by
  zero, and `max == INT_MAX` overflows signed `max + 1`.
- **#2726** — `batch_decode` was `char[]` and the ring chunks `char data[]`, cast to
  `struct sample_t *` (16-bit). The alignment was the linker's luck, not a guarantee.

## Approach

- **Stats:** `bh_val[64]`, `ws_val[32]`, and `%.15g` for the score. Values below 1e15 still print
  as exact integers; larger ones use scientific notation (~22 chars), so the row never truncates
  and the buffer bound is proven.
- **RNG:** `if (max <= min) return min;` in all three helpers, and the range computed in
  `int64_t` before the cast, so an empty/reversed range cannot divide and `INT_MAX` cannot overflow.
- **Audio:** the two byte buffers are now `int16_t[]` (the type the mixer reads), so the
  `sample_t *` casts no longer increase alignment. The two malloc-backed casts (`pcm_all`, `mono`)
  hop through `void *` with a comment — malloc is maximally aligned; those were warnings about the
  static type, not the object.

## Tasks

- Widened the stats buffers and changed the score format.
- Guarded the three rand helpers and widened their arithmetic.
- Typed the two audio buffers; commented the malloc casts.
- Added `test_rand_bounds()` and gave `test_util_cards` the `util_deck.c` link it now needs;
  regenerated `tests/gates/path-map.toml`.

## Verification

- [x] `-Wformat-truncation=2` at `stats.c`: **0** (was 2)
- [x] `-Wcast-align=strict` in `audio.c`: **0** (was 4)
- [x] `test_util_cards` 147 passed; `test_audio` and `test_audio_ogg_bounds` pass
- [x] `make edit-gate` — ok (5 suites, 14 s)
- [ ] `make landing-gate` — could-not-audit in this checkout: no bootable runtime

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

Closes #2724, #2725 and #2726. The remaining `-Wcast-align` sites are `graphics.c`/`swizzle.c`,
whose pointers come from `malloc` or typed arrays; they are unchanged by this batch.
