---
type: test
status: done
area: test
tags: [chg, tests, jokers, consumables, capacity]
created: |
---

# CHG-2047-capacity-rules

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

Two capacity rules decide whether the player can acquire an item at all:

```c
bool game_util_has_room_in_jokers() {
    int used_slots = g_game_state.jokers.joker_count - g_game_state.jokers.negative_count;
    return used_slots < g_game_state.economy.joker_slots;
}
bool game_util_has_room_in_consumables() {
    return g_game_state.consumables.item_count < g_game_state.economy.consumable_slots;
}
```

The issue reports that neither name appears in any test source, and asks for
that to be verified rather than assumed — 34 suites link the real
`src/game_util.c`, so absence by name proves nothing. **It is a real gap, and
the proof is a measurement rather than a grep.**

I put a `fprintf` probe in each function and ran the **whole** host suite:

```
PROBE has_room_in_jokers        0 calls across every suite
PROBE has_room_in_consumables   0 calls across every suite
```

A control that called both functions directly fired both probes and returned the
correct answers, so the zero is a measurement and not a dead probe:

```
PROBE has_room_in_jokers      -> 1 (expect 1, i.e. room)
PROBE has_room_in_consumables -> 1 (expect 1, i.e. room)
```

`make test` passed throughout with the probes in, so the suite is otherwise green
and the zero is not a side effect of a broken build.

**The obvious indirect route is closed too.** The in-file caller
`game_util_can_tarot_be_used()` (`src/game_util.c:233`) is weak-stubbed to
`return true` in both `test_stubs.c:636` and `test_events_score.c:153`, so any
suite reaching Judgement through it gets an unconditional `true` and the real
rule never runs. The probe is what rules that out; assuming it would have been
the third name-based mistake.

**Nearest existing cover, and why it is not enough.** `test_game_shop.c:677`
(test 14) pins the *behaviour* that a negative joker bypasses the slot check, and
does so through a different function: the `util_shop.c:11` twin
`game_util_is_joker_slot_available()`, which computes the same formula inline. So
the arithmetic is asserted elsewhere only for `negative_count == 1` at capacity.
The boundary pair, the all-negative case, the degenerate states and the entire
consumables rule are pinned nowhere.

## Approach

Call the two real functions directly, from a new `test_capacity_rules` suite
linking the same set as `GU` (the real `src/game_util.c`; both rules are pure
reads of game state, so the stubs are irrelevant to what is asserted). The
`util_shop` twins are deliberately not linked — this suite is about the two
functions the issue names, and the twins' behaviour is already covered.

Six cases, in the order the issue asks for:

1. **Capacity boundary, both sides.** `used == slots` is full (false);
   `used == slots - 1` has room (true). An off-by-one either way is the defect.
2. **Negative jokers do not consume a slot.** `(3,1) (3,2) (3,3) (4,3)` and
   `(3 neg, 3 slots=1)` all report room. `(3,3)` — every joker negative — is the
   case a sign error breaks worst, and `(3,3,1)` is the one that shows the count
   of *cards* is not what the rule consults.
3. **Degenerate states.** `joker_count == 0` is room. For
   `negative_count > joker_count` the issue asks what it *should* do, not only
   what it does. See "The degenerate state is a latent trap" below.
4. **Consumables.** The same boundary pair, plus `slots == 0` with a
   non-zero count.
5. **The asymmetry, stated as an assertion** rather than left implied.
6. **The Fool / Judgement interaction** the neighbourhood special-cases:
   Judgement follows `has_room_in_jokers()` exactly, Fool follows
   `last_used_consumable_item_type` and is *independent of slot room*.

## Tasks

- [x] Rebase onto `github/main` before touching the shared list
- [x] Measure coverage instead of grepping names (probe + non-zero control)
- [x] Check the weak-stub route (`can_tarot_be_used`) rather than assuming
- [x] Find and read the existing `test_game_shop.c` test 14 partial cover
- [x] Add `test_capacity_rules.c` against the real functions
- [x] Wire the target into `tests/unit/Makefile`, keeping every existing target
- [x] `make check-test-targets` (93 suites) and its selftest
- [x] Mutation table: 6 mutations, each caught, restore cmp-verified
- [x] Change record and INDEX row

## Verification

`make test_capacity_rules && ./test_capacity_rules` → **exit 0**:

```
PSP #2047 capacity rules
── capacity boundary: jokers
  used==slots -> no room; used==slots-1 -> room
── negative jokers do not consume a slot
  (3,1) (3,2) (3,3) (4,3) (3,3 slots=1) all report room
── degenerate states
  (2,5) agrees with the coherent (2,0): no positive underflow
── capacity boundary: consumables
  full / one-short / zero-slots pinned
── the asymmetry is intentional, not an oversight
  (1 joker,1 negative,1 slot) room; (1 consumable,1 slot) full
── tarot Fool / Judgement gates
  Judgement follows joker room; Fool follows last-used, not room
PASS: capacity rules
```

**Mutation table** — one branch edited at a time in the real `src/game_util.c`,
rebuilt with `make -B`, run:

| mutation | result | aborting case |
|---|---|---|
| jokers: drop the negative subtraction | **caught** | `negative jokers do not consume a slot` |
| jokers: flip the subtraction sign (`-` → `+`) | **caught** | `negative jokers do not consume a slot` |
| jokers: invert the comparison (`<` → `>`) | **caught** | `capacity boundary: jokers` |
| jokers: off-by-one (`<` → `<=`) | **caught** | `capacity boundary: jokers` |
| consumables: off-by-one (`<` → `<=`) | **caught** | `capacity boundary: consumables` |
| consumables: invert the comparison (`<` → `>`) | **caught** | `capacity boundary: consumables` |

**6/6 caught, 0 survivors.** The unmutated control passes first, so the table is
not measuring a suite that fails anyway.

**Restore discipline.** A pristine copy is taken before any edit; every mutation
is written from that copy, never from the previous mutant. After the run,
`cmp` reports the restored file **IDENTICAL** (sha256 prefix `5e0b136af7ba` both
before and after) and the suite passes again.

The first run of the harness reported the mutations correctly but failed its own
post-restore check, because `make` saw a restored `game_util.c` whose mtime was
older than the binary and declined to rebuild — a stale mutant would have been
executed. That was a flaw in my harness, not in the test; it now builds with
`make -B` and the post-restore run passes. Recorded because a mutation table
that does not force its own rebuild is not evidence.

`make check-test-targets` → `OK — 93 suites, every one wired, defined before all,
and carrying its own rule`. `make check-test-targets-selftest` → all cases behave.
`make test` passes with the new target included.

## The asymmetry is intentional

`has_room_in_jokers` subtracts a modifier; `has_room_in_consumables` does not.
**This is intentional, and the suite asserts it** so the wrong one is not
"fixed" later.

The justification is that there is nothing to subtract. The only consumer-side
discount in the game is `CARD_EDITION_NEGATIVE` on **jokers**: `game_items.c:494`
increments `negative_count` for a negative joker and `game_items.c:377` decrements
it on removal, and every other reader of `negative_count` is joker code
(`challenge.c:642`, `events_actions_spectral.c:140`, the slot math at
`game_util.c:28`, `util_shop.c:12`, `draw_gameplay.c:517`, `ingame.c:329`).
Consumables carry no edition and no negative count, so the two rules cannot be
merged without inventing a field that does not exist. The test pins the
observable consequence — one negative joker at one slot gives room, one
consumable at one slot does not — which is what a later "fix" would break.

## The degenerate state is a latent trap, not a live bug

`negative_count > joker_count` should not happen. The function has no guard: the
subtraction is on `int`, so `used_slots` goes negative and the comparison reports
**room** — the same answer an empty row gives. It does *not* underflow into a
huge positive, because signed overflow is not a thing here.

So the suite asserts what it *should* do rather than freezing the accident: the
incoherent state `(2 jokers, 5 negative, 3 slots)` must agree with the coherent
neighbour `(2, 0, 3)`. A sign flip or a dropped subtraction breaks that equality,
so the assertion bites; and if it ever fails for a different reason, the
invariant has genuinely been violated in the game and the state deserves a real
answer rather than a clamp inside this function.

Every writer keeps `negative_count <= joker_count` (`game_items.c:377` decrements
only when a joker is actually removed and the count is positive), so this is
unreachable today. I did not add a guard, because a clamp would be an
unrequested behaviour change to game logic in a test PR.

## Notes

**Two identical twins exist, and that is a drift risk worth flagging.** The same
formulas are inlined a second time:

| function | file:line |
|---|---|
| `game_util_has_room_in_jokers` | `src/game_util.c:250` |
| `game_util_is_joker_slot_available` | `src/util_shop.c:11` |
| `game_util_has_room_in_consumables` | `src/game_util.c:246` |
| `game_util_is_consumable_slot_available` | `src/util_shop.c:15` |

The `util_shop` pair has 3 and 5 call sites respectively, so the *same* capacity
rule is decided in two places for two different sets of callers. Nothing keeps
them in step. That is a consolidation candidate, not a defect, and out of scope
here — but it is the reason `test_game_shop.c` can assert the negative-joker
behaviour while the function named in this issue goes unexecuted.

**No game code changed.** `git diff` touches `src/` nowhere; this is a test
target, its Makefile wiring, and this record.

**Formatting.** `git clang-format --staged` only. The added lines are formatted
in place; no whole-file `clang-format` was run.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — checked, nothing to update:
  - [x] `docs/project/CONTEXT.md` — no key files or constraints changed
  - [x] `docs/project/REFERENCES.md` — no skills or docs added/removed
  - [x] `docs/project/WORKFLOWS.md` — no build/test/deploy commands changed
  - [x] `docs/ARCHITECTURE.md` — no layer structure changed
  - [x] Ran `bash scripts/check-context.sh` — passed

## See Also

- [[docs/changes/INDEX|Change records]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
