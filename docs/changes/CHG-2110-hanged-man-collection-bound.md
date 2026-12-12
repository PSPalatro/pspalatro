# CHG-2110-hanged-man-collection-bound

The Hanged Man's collect loop wrote every selected card into two stack slots.

## Context

#2110 reported that `src/events_actions_tarot.c` collected Hanged Man's targets
into `int card_indexes[2]` / `struct Card *cards[2]` with no bound on the write
index, so a third selected card wrote `card_indexes[2]` and `cards[2]`.

The issue also noted the later record loop *did* guard
(`for (i = 0; i < count && i < 2; i++)`), which is what makes this a two-site
disagreement rather than a bound that was never known.

Verified present on `github/main` before any edit, and reproduced.

## Approach

Bound the collection loop at the card's own `max_targets` and let the recorded
count be whatever the loop actually collected, so the two cannot disagree.

The bound is `TAROT_HANGED_MAX_DESTROYS 2`, sized from so the arrays and every
loop that indexes them read the same constant. Its value is the reference's,
not a number chosen here: `game_data.c:279` carries
`{ TAROT_TYPE_HANGED_MAN, "Hanged Man", 1, 2, 2, 1, { "Destroys up to", "#52#-
selected cards", … } }` — min 1, max 2 — and `game_util_can_tarot_be_used()`
(`game_util.c:233`) is what already enforces 1..2 against
`selected_cards_count`. The card's text and the port's own table both say "up
to 2"; the loop was the only thing in the file that did not.

The record loop's `&& i < 2` is removed rather than kept. It was not a second
bound — it was masking the collect loop's overrun while letting the count
itself through unclamped, which is the actual defect.

### Behaviour with more than two selected

Balatro destroys **the first two selected cards in hand order** and ignores any
further selection. That is what "Destroys up to 2 selected cards" means, and it
is what the port's `game_util_can_tarot_be_used()` gate already promises: more
than two selected is not supposed to be reachable through the normal use path.
The fix therefore encodes no new rule — it makes the loop obey the one already
in the table.

### Why the overflow was reachable at all

`game_util_can_tarot_be_used()` gates on `selected_cards_count`, a **counter**,
while the collect loop walks the per-card `selected` **flags**. The two are
maintained separately, and the input path is where they diverge:
`input/input_game.c:230` refuses a sixth selection only by reading the counter,
and the counter is separately clamped to 5 at `:247`. Any path that sets a
`selected` flag without keeping the counter in step with it reaches this loop
with more selected cards than the gate saw. The test constructs exactly that
state, so the bound is pinned against the counter/flag divergence rather than
against a state the game cannot currently produce.

This is recorded as a latent-but-reachable defect, not as an invented
harness state: the fix is required whether or not a third selection is
reachable today, because the write past the end is undefined behaviour on a
32 MB device regardless.

## Tasks

1. Reproduce: select 3 cards, apply Hanged Man, read the recorded destroy
   count off the live event mid-coroutine.
2. Add `TAROT_HANGED_MAX_DESTROYS` and bound the collect loop with it.
3. Drop the now-redundant `&& i < 2` clamp in the record loop.
4. Pin the bound and the record's self-consistency in the host suite.

## Verification

Two tests in `tests/unit/test_automated_events.c`, both driving the real
coroutine through `automated_event_run()`:

- `test_hanged_man_collection_is_bounded_to_two` — reads
  `USE_TAROT_HANGED_COUNT` / `IDX0` / `IDX1` off the live event as they are
  recorded (before the burn hold, so an out-of-bounds destroy cannot corrupt
  the hand first), then asserts the count is ≤ 2, that every index named is a
  real selected hand slot, and that they are the first two selected cards in
  hand order.
- `test_hanged_man_three_selected_destroys_exactly_two` — the end state: 3
  selected + 1 unselected in, exactly 2 destroyed from hand and full deck, the
  third selected card surviving in place.

The first reads the event's own params rather than a restatement of the
arithmetic, which is what makes it falsifiable: the pre-patch values are
below.

### The pre-patch numbers

`recorded_count=3 idx0=70444360 idx1=1 hand_count=4`

Note `idx0`. The overrun was **not** merely adjacent-slice damage — writing
`cards[2]` landed on `card_indexes[0]` and overwrote it with a pointer value, so
the *first* destroy's recorded index was garbage, not just the third's. The
loop's two arrays are adjacent on the stack, and `cards[2]` is 4 bytes of
pointer + padding into `card_indexes[0]`. The value differs per run (70444360,
47326536) because it is a stack address.

That is the whole bug in one line: `USE_TAROT_HANGED_IDX0` was a stack address.

The third destroy did not even read a stale param. `USE_TAROT_HANGED_IDX0 + 2`
is `params[5]`, which is `USE_TAROT_CONV_TYPE` (`events_actions_tarot.c:47`) —
a different field of the same event, which the Hanged Man branch never writes.
`TAROT_HANGED_WAIT` then used it as a hand index.

### Falsifiability

| tree | suite | result |
|---|---|---|
| unpatched `src/events_actions_tarot.c` (test applied) | `test_automated_events` | **rc=134** — `Assertion failed: (recorded_count <= 2)` |
| patched | `test_automated_events` | rc=0 |
| patched, all suites | 108 built, run by exit code | **PASS=108 FAIL=0** |

Verified red by `git stash push src/events_actions_tarot.c` with the test in
place: the suite aborts on the new assertion while every pre-existing test in
it, including the #985 Hanged Man end-state test, still passes. The two suites
fail for different reasons and only the new one is red — the old test selects 2
cards, which the old loop survived.

ASan is disabled on this platform (`tests/unit/Makefile:7-10` — `sanitizer_malloc_mac`
CHECK failure), so the out-of-bounds write is witnessed by its observable
consequence rather than by a sanitizer report. That is the stronger claim: the
test does not merely prove "an overflow happened", it proves the recorded index
was a stack address.

## Notes for review

- `test_automated_events.c` now includes `auto_event_macros.h`. It needs
  `struct AutomatedEvent` complete to read `params[]` off the live event; a
  forward declaration is not enough. The header is the same one three other
  suites already include for the same reason.
- The bound is a named constant rather than a bare `2` so the arrays
  (`card_indexes[TAROT_HANGED_MAX_DESTROYS]`) and the loops cannot drift apart
  again — the defect *was* two sites disagreeing about one number.
- No PPSSPP runtime was available (MCP `:8000` down), so this is
  host-verified only, as the issue anticipated. Nothing about the change is
  draw-path visible: the burn and its two dissolves are unchanged for the 1- and
  2-card cases that the game actually offers.