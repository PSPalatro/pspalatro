---
type: doc
status: done
area: project
tags: [jokers, invariants, tests]
---

# CHG-2054-joker-negative-invariant

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

#2054 asks about `game_util_has_room_in_jokers()`:

```c
int used_slots = g_game_state.jokers.joker_count - g_game_state.jokers.negative_count;
return used_slots < g_game_state.economy.joker_slots;
```

`negative_count` is a cache of how many jokers in the row carry
`CARD_EDITION_NEGATIVE`, so it can never exceed `joker_count`. If it ever did,
`used_slots` goes **negative** and the predicate reports "room" — the same
answer an empty row gives. No frame shows the joker row's fullness, so no golden
would catch it; the player is simply told they have room when the row state is
impossible.

The state is unreachable from every current writer, which is why this is a guard
and not a fix: the trap is a *future* writer forgetting its bookkeeping.

## The design question, answered first

#2054 says this must be settled before choosing a fix: **can `used_slots` exceed
`joker_slots` through no bug at all?** It says the answer may change what the
correct answer is.

**Yes — and the predicate already handles it.** Painted Deck is `-1 joker slot`
(`game_data.c:68`, `joker_slot_mod = -1`, applied at `game_state.c:303`), the one
negative modifier in `g_deck_configs`. A player holding 5 jokers on a 4-slot row
is over capacity through no bug, and `used < slots` correctly answers "no room"
there.

This is why option 3 (clamp inside the predicate) is wrong on two counts beyond
the issue's own reasoning: the clamp would not touch this case at all
(`negative_count` is already `0` there), and it would add a hot-path check for a
state that should not exist. So: **no predicate change.**

Option 2 (derive the count) remains the real fix and remains out of scope — it
deletes the field and touches the save format, which needs a migration.

## Approach

Option 1, as the issue recommends: assert the invariant where the count is
maintained.

- `game_items.c` `game_add_joker()` — assert after the paired increments.
- `game_items.c` `game_remove_joker()` — assert after the shift, plus
  `negative_count >= 0`. This is the only site where the two counts could drift
  apart, and its existing guard is on both the edition and a positive count.

Plain `assert`, not `DEBUG_PRINTF`: `DEBUG_PRINTF` compiles out under
`DEBUG=0` (the default release build, `Makefile:14`) and there is no `NDEBUG`,
so `assert` stays live on hardware — which is the whole point of making a
silent failure loud.

## Tasks

- [x] Answer the design question by measurement, not by reading
- [x] Add the invariant assert at both maintenance sites
- [x] Add `test_joker_negative_invariant` linking the **real**
      `game_items.c`, so add/remove are exercised rather than restated
- [x] Prove the guard fires, and that it is the guard doing it (see below)
- [x] `make -C tests/unit all` green; PSP `make` green

## Verification

- [x] Build passes (`make clean && make`) — exit 0
- [x] Tests pass (`make -C tests/unit all`) — exit 0, 100 suites
- [x] Visual verification — not applicable; no frame changes. The predicate's
      behaviour is untouched, so no golden is affected and none is needed.

### The guard was watched failing

A guard nobody has seen fire is a guard nobody knows works, and this one cannot be
reached through the public API — that is the premise of the issue. So a
throwaway control forged the state (`negative_count = 5 > joker_count = 2`) and
called the real `game_add_joker`:

| build | result |
|---|---|
| guard present | `Assertion failed ... game_items.c:508`, **exit 134** (SIGABRT) |
| guard removed | `GUARD DID NOT FIRE`, **exit 0** |

Both arms, because either alone proves nothing: the first shows the guard
fires, the second shows that firing was the guard and not something else. The
source was restored byte-identical afterwards (`cmp` clean) and the control
deleted — it is a control, not a suite, since keeping a test that asserts on
SIGABRT would pin the mechanism rather than the behaviour.

The suite itself deliberately asserts **no** expected answer for the incoherent
state, for the reason #2047 gives: freezing `true` would lock in an accident.
It pins the two facts the fix rests on — that the incoherent state agrees with
its coherent neighbour, and that over-capacity is answered correctly — so a sign
flip or a dropped subtraction is caught without deciding what the answer ought
to be.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [x] `docs/ARCHITECTURE.md` — not needed; no layer or key-path change
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

Three wrong turns worth recording, because each was a plausible-looking move:

**The first mutation table was worthless and I deleted it.** It removed the guard
and asserted the suite still passed — but the suite cannot reach the violation,
so it passes either way. A control that cannot fail is not a control. Replaced
with the forge-and-abort pair above.

**The control's link line fought me for several attempts** — `clang` by hand,
then `gcc`, both reporting missing symbols for `game_util_is_joker_slot_available`
and a duplicate `game_mark_edition_discovered`. The suite links the same two
files, so the difference was `-ffunction-sections`/`--gc-sections` plus
`-Wl,-dead_strip`. Building the control through the suite's own toolchain and
link set resolved it; my stub for `game_mark_edition_discovered` was also wrong,
since `game_util.c` supplies that symbol.

**`CARD_EDITION_NONE` does not exist.** The plain edition is
`CARD_EDITION_BASE` (`types.h:165`). Worth noting because `NONE` is the obvious
guess and the compiler only catches it at the use site.

`git clang-format --staged` reformatted untouched lines in `game_items.c` on the
first pass (the file is not format-clean at HEAD). Scoped the format to the
staged range so the diff stays at the two asserts plus the include.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]