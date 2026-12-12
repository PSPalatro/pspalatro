# CHG-1849-revert-1845-pack-release

| Field | Value |
|-------|-------|
| Created | 2026-09-27 |
| Last updated | 2026-09-27 |
| Owner | build agent |

## Context

`1df0ce19` ("a tarot used during an open pack now releases the substage",
PR #1848, `cf2a4a11`) was merged in good faith and is **wrong**. It is reverted
here. The change record it wrote, `CHG-1845-tarot-pack-release.md`, carries a
`Reverted` section explaining why.

The reported symptom was real — the player's log ends on 13 consecutive
snapshots at `stg=3 sub=1` (`SHOP / BOOSTER_HAND`) — and the reasoning about the
port was correct. The error was in what the fix concluded.

## Approach

Revert the sub-stage transition and restore the #1833 behaviour (focus returns
to the pack), then file the real defect in #1850.

`functions/button_callbacks.lua:2208-2227`, the tail of `G.FUNCS.use_consumable`,
is decisive:

```lua
if (prev_state == G.STATES.TAROT_PACK or ... ) and G.booster_pack then
  if area == G.consumeables then
    G.booster_pack.alignment.offset.y = G.booster_pack.alignment.offset.py
    G.booster_pack.alignment.offset.py = nil
  elseif G.GAME.pack_choices and G.GAME.pack_choices > 1 then
    G.GAME.pack_choices = G.GAME.pack_choices - 1
  else
    G.CONTROLLER.interrupt.focus = true
    G.FUNCS.end_consumeable(nil, delay_fac)
  end
```

- `area == G.consumeables` is the **owned**-consumable case: restack the pack
  and **stay in it**.
- Only the `else` branch — a **pack-sourced** consumable with the choices
  exhausted — reaches `end_consumeable` and leaves the pack.

The port's `pack_open` arm covers the owned-consumable case, so the reference
keeps the player there. `game_go_to_stage(SHOP, SHOP_MAIN)` was the port
inventing an exit the game does not have.

## Alternatives rejected

- **Keep the fix and justify it as a playability improvement** — the reference is
  the specification. A divergence needs a reason, and "the player was stuck" was
  a misdiagnosis: the player was stuck because they could not *reach* their
  tarot, not because the game wanted them elsewhere.
- **Make the pick limit satisfiable** (decrement `booster_item_count` in the
  consumable cleanup arm) so the exit becomes legitimate. It would still leave a
  screen the reference keeps you in, and it fabricates a pack pick that never
  happened.
- **Revert the whole #1845 branch including the test-harness fix** — the strong
  `game_go_to_stage` definition in `test_events_actions.c` is unrelated to the
  mistake and is worth keeping. `test_stubs.c:19` still provides a weak no-op.

## Outcome

`src/events_actions_tarot.c` `USE_TAROT_END` is back to the #1833 behaviour:
focus returns to `INPUT_FOCUSED_ZONE_BOOSTER_ITEMS` and the player stays in the
pack. The host case asserts focus **and** that the sub-stage is unchanged, so a
future re-introduction of the exit fails the suite.

The real defect is filed as #1850: in `BOOSTER_HAND` the port has no binding
that reaches `INPUT_FOCUSED_ZONE_CONSUMABLES`, so an owned tarot is unreachable
while a pack is open. That is a missing route, not a wrong exit.

## Process note

The reverted fix passed a host test whose assertion encoded the mistake, and a
mutant control that only proved the assertion was load-bearing. Neither consulted
the reference. A green suite showed the code did what the test said, not that it
matched the game — and a reviewer's first question about any behavioural change
should be *what does the reference do here*, asked before the fix rather than
after the merge.
