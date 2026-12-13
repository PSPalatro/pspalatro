# CHG-1829-harness-gameid-hold

| Field | Value |
|-------|-------|
| Created | 2026-09-26 |
| Last updated | 2026-09-26 |
| Owner | build agent |

## Context

Not a product change. Two harness fixes found while trying to reproduce a
player-reported SFX defect (#1829), landing separately so the product change
stays clean.

## Change

`scripts/playthrough.cjs`:

1. **The game id was hardcoded to `PSPalatroBGTest`.** PPSSPP derives the ms0
   game directory from the EBOOT's title, and a build that does not override
   it mounts as `PSPalatro`. The harness installed its runtime into a
   directory the game never reads, so the game booted with no assets and the
   emulator exited or hung before any state file appeared:
   `FATAL: play_state.txt never appeared (emulator exited after 96s)`.
   Now installs into both ids in both memstick roots, and `stateFile()` looks
   in both.

2. **`hold(button, ms)` wired in** from the primitive #1820 measured but never
   consumed. `input.buttons.press` takes its duration in emulated frames and
   waits them out in real time, so it cannot land an exact number of key
   repeats — a short press is below `REPEAT_DELAY` (24 ticks) and does
   nothing, a long one fires several at once. `input.buttons.send` merges per
   button and holds across calls, so send → wall-clock sleep → release gives
   a real hold of host-chosen length. #1820 measured 300ms inert and 1200ms
   advancing focus by 4.

`hold` currently has no caller: the only flow that would need it is blocked
by the run-setup navigation gap (below). It is wired, documented, and inert
rather than absent, so the next lane does not have to re-derive it.

## Verification

`menu-to-blinds` against a `PLAYTHROUGH_TEST=1` build:

```
ok 1 boot at splash   ok 2 splash → menu   ok 3 focus moves
ok 4 focus to Play    ok 5 enter run setup
FAIL 6 focus Start: hl=0 want 2
FAIL 7 Start → blinds: "input.buttons.press" timed out
5/7 steps passed
```

Steps 6–7 are the **pre-existing** run-setup navigation gap from #1766/#1820,
not a regression from this change. The harness booting at all is the
demonstration here: before the game-id fix it could not reach step 1.

## The defect this was NOT

The investigation started from #1829, a player report of cycling soundbites.
Three candidate causes were measured and **disproved**:

- **Phantom input.** The pad reports `btns=0`, `Lx=0`, `Ly=0`, `adir=0`
  constant across 200 frames with no input. Clean.
- **A stuck card counter.** `automated_event_draw_cards` runs once and
  terminates: `params[0]` 8 → 0, deck 52 → 44, then exits.
- **The scripted boot SFX.** All 17 observed triggers are the normal opening
  sequence: 8 navigation sounds walking menu → run setup → blinds, then one
  `SFX_CARD_FAN` and 8 `SFX_CARD_SLIDE` for the opening hand deal.

An earlier claim that a pad rest-state seed "reduced triggers 21 → 15" was
noise from a symptom that did not exist, and is recorded here so it is not
re-derived.

## Not reproducible from the harness

The `menu-to-shop` flow written to reach mid-hand (where the player hears it)
**cannot pass run setup** — steps 6–7 fail exactly as above, so no flow gets
past the run-setup screen. Reaching mid-hand or shop from the harness is
blocked on that navigation gap, which is #1766/#1820's subject. The flow was
removed rather than landed as a known-red test.

Refs: #1820 (hold primitive), #1766 (run-setup navigation), #1829
(not-reproduced), #1825 (music, merged `7c6f062e`), #1823 (SFX clip,
merged `7faaa791`).
