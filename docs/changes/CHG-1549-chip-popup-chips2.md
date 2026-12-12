---
type: change
status: archived
area: project
tags: [chg, chip,popup,chips2]
created: |
---

# CHG-1549-chip-popup-chips2

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

The remainder of #1537 after #1544 landed the pulse half. When the chip counter gains, the
reference does two more things than the port did — read from the archive
(`unzip -q "$RUNTIME/Balatro.exe" -d <local>/tmp/balatro-love`), `functions/common_events.lua:41-66`:

```lua
function ease_chips(mod)
    …
    --Popup text next to the chips in UI showing number of chips gained/lost
        chip_UI:juice_up()
    --Play a chip sound
    play_sound('chips2')
```

`chips2` is a *different* sample from `chips1`, which the port already had and already used for
the scoring chip increment (`SFX_CHIPS`, `src/automated_events.c:198`). The port had no `chips2`
in `enum SfxId`, no mapping for it, and nothing in the chip path juiced. `resources/sounds/chips2.ogg`
is already in the archive beside `chips1.ogg`, so this needs no asset work: an enum entry, a
mapping and the wiring.

## Approach

**The cue is the chip popup's.** The port's chip popup is the scoring floater typed
`SCORE_NUMBER_ADD_CHIPS` — the `+N` that appears in the sidebar column (`game_draw_score_number`,
`src/draw_gameplay.c`), i.e. the popup the reference's own comment on that line names. It is
queued from the `ADD_SCORE_CHIPS` stage (`src/automated_events.c:210`) and drawn from
`g_game_state.score_number`. So:

- `event_init_show_number` **arms** the cue when the popup is a chip popup — the juice amplitudes
  and a start marker — but does not fire it.
- `event_func_show_number` **fires it on the popup's first visible frame** (the `start_delay` gate
  there has just drained): `audio_play_sfx(SFX_CHIPS2, …)` once, and the kick from that frame on.
  The screen's stacking delay (`g_floater_stack * 18`) therefore cannot put the sound ahead of the
  popup it belongs to.

**Amounts are the reference's, not tuned.** `Moveable:juice_up()` with no arguments
(`engine/moveable.lua:250-267`): `amount = 0.4`, `r_amt = ±0.6·amount` with the sign from
`pseudorandom_element({±0.6·amount})`. The `×0.4` Card wrapper (`card.lua:4335`) does **not** apply
— the reference juices a `UIElement`, not a Card. The sign is drawn from the cosmetic stream
(`game_util_cosmetic_rand`, the #853 split), never the gameplay RNG. The kick is composed the way
the port composes every other juice (`event_func_juice` writes a *multiplier* into
`draw->juice_scale`): `scale *= 1 + juice_scale_mod(0.4, t)`, and the quad's angle takes
`juice_rot_mod(±0.24, t) · 2` (the 2× is `moveable.lua:448`, `des_r = T.r + juice.r*2`). Of the two
things the popup draws, only the backdrop quad carries an angle, so the text rides the scale kick
alone. The pre-dip (`moveable.lua:264`, `VT.scale = 1 − 0.6·amount`) is **not** modelled: the popup
pops in from scale 0 on the same frame the kick starts, so a 0.76× dip on a scale already at 0 is
unobservable, and this element has no VT spring.

**Gates held.** Reduced motion still plays the sound — `juice_up()` returns early under it
(`moveable.lua:251`) but `play_sound('chips2')` on `:62` is outside that call — and applies no kick,
matching the port's existing reduced-motion branch. `chips1` keeps its own use untouched: the popup
path plays `chips2` and never `SFX_CHIPS`.

**One mapping, shared by the loader and the tests.** `g_sfx_paths` was a `static` array in
`audio.c`, invisible to the host suite, so #1485's ask ("a mapping that silently resolves to nothing
cannot pass") could not be answered there. It is now `audio_sfx_path()` — a `static inline` in
`audio_api.h`, the same place and shape #1485 used for `audio_sfx_step_fp` — and `audio_load_all_sfx()`
walks it. A missing entry, an out-of-range id, or a copy-pasted `chips2 → chips1.ogg` is a failing
host case instead of a silent no-sound in game; the loader also logs and skips a NULL path rather
than dereferencing it. `SFX_COUNT` goes 30 → 31 against `MAX_SFX_TYPES 32`, asserted in the suite.

**Volume is the port's one non-reference constant, and it is recorded as such.** The reference calls
`play_sound('chips2')` with no volume (LOVE's default 1.0); every scoring cue in this port sits at
0.4 (`chips1`/`multhit1`, `automated_events.c:198,230`), so chips2 joins that row at 0.4 rather than
arriving at 2.5× its siblings' level. `CHIP_POPUP_SFX_VOLUME` in `src/entity_event.c` carries that
reason. Pitch is native (1.0) — the reference passes no `per` either.

## What this does not do

- `state_events.lua:1041` (`if hand_chips*mult > 0 then … play_sound('chips2')`) is the second site:
  the round-score counter easing up at the end of a hand. It is a *counter* cue, not the popup's, and
  wiring it would be a second trigger the issue did not ask for. Recorded here as the next row-level
  gap; `ease_chips`'s own call site (`button_callbacks.lua:2891`, `ease_chips(0)` at round end) is
  the third.
- `ease_discards` (`:137`) and `ease_hands_played` (`:176`) also play `chips2`. The port has both
  counters in the sidebar and neither cue; same reason, its own row.
- `multhit2` (the reference's `x_mult` sound, vol 0.7) remains collapsed into `multhit1` — #1485's
  recorded family-collapse question, unchanged here.

## Tasks

- [x] Add `SFX_CHIPS2` + the `chips2.ogg` mapping, in the header both the loader and the tests read
- [x] Fire `chips2` on the chip popup's first visible frame (not on the frame it is queued)
- [x] Kick the popup with `juice_up()`'s own defaults, composed like every other port juice
- [x] Keep `chips1` on its scoring-eval use; keep the reduced-motion gate on the kick alone
- [x] Assert the mapping resolves and is unambiguous; assert the cue and the kick per popup

## Verification

- [x] `test_audio.c` — every id in `[0, SFX_COUNT)` resolves to a `resources/sounds/…` path,
      out-of-range ids return NULL, `chips2 → chips2.ogg` and distinct from `chips1.ogg`, no two ids
      share a sample, and `SFX_COUNT (31) <= MAX_SFX_TYPES (32)`
- [x] `test_events_score.c` — `test_chip_popup_cue`: no cue while queued; `chips2` fires exactly once
      on the first visible frame (`SFX_CHIPS` stays 0 on that path); the kick arrives with amount 0.4
      and |rot| 0.24; the drawn scale equals `1.5·(1 + juice_scale_mod(0.4, t))` at frame 9 and
      returns to pop_in's 1.5 by frame 25; a mult popup plays no chips2; reduced motion plays the
      sound with no kick
- [x] **Assertions have teeth** — measured, not assumed: neutering the scale composition fails
      `test_chip_popup_cue` at the drawn-scale comparison; commenting out the `audio_play_sfx` call
      fails it at `g_sfx_plays[SFX_CHIPS2] == 1`; pointing the mapping back at `chips1.ogg` fails
      `test_chips2_maps_to_its_own_sample`. All three reverted after measuring.
- [x] Full host suite — `HOST_TEST_RC=0`, every suite in `TEST_TARGETS`, run from a `tests/unit
      clean` (that Makefile has no header dependencies, so a header-only change dirties no target
      and a stale binary would report green)
- [x] Clean PSP build — `make clean && make`, rc 0. **This is the run that matters for
      `src/audio.c`**: nothing in the host suite compiles that file, so the two remaining
      `g_sfx_paths` references in its debug prints (`audio.c:622,709`) stayed invisible to a green
      `make test` and were caught by the PSP build — the same way the next stale reference would be
- [x] Change-record gate and the rest of the seam — `check-chg-record.sh` (filename/H1/INDEX row
      agree, id unique on the mainline base), `check-context.sh`, `check-doc-index.py`,
      `doc-status.py --check`, `check-conflict-markers.sh`
- [x] Memory budget — 13,379 KB free (budget 11,776 KB) on the built ELF. The new entry costs one
      path string in `.rodata`; the sample's own PCM is unchanged from the archive
- [x] cppcheck — `--enable=all --inconclusive -q src/` exits 0, and no finding lands on a line this
      branch added in `audio_api.h`, `audio.c`, `entity_event.c` or `game_types.h` (the tree's 551
      style/information notes are pre-existing, and the gate keys on the exit code)
- [ ] Golden frames — deferred, and *not* this lane's step: `make dev`/`make profile` cannot build
      while #1520's unity-order guard is armed on `src/ui/sidebar.c` (fix in flight as #1589), and a
      frame can only move here if a chip popup is on screen at the capture instant. A visual pass
      belongs with the deployed build once #1589 lands.

## Context sync

- [x] `docs/animation-requirements.md` §3 row 3 carried "counters pulse … + `chips2` — **neither is
      wired (#1537)**": the pulse landed as #1544 and the cue here, so the row now says what landed
      and what is still open (the counter cues, above)
- [x] No ownership, path or architecture change; ran `bash scripts/check-context.sh` — passes

## Notes

- The chip popup's juice state lives on the `ScoreNumberState` singleton (the drawn popup is one
  object; concurrent floaters already overwrite each other's text/scale on a last-writer-wins basis).
  A second chip popup re-arms and re-kicks; the sound fires once per popup, spread by the same 18-frame
  stacking stagger the popups themselves use.
- The cue is armed on the event, not on the score state, so the degenerate path where the event
  queue is full and the oldest floater is force-completed (`event_complete`, #1061) still fires one
  `chips2` for a chip popup that was never drawn: the chip gain was real and the reference's sound
  belongs to the gain, so a stray cue is closer to the reference than silence. It cannot happen
  without `MAX_EVENTS` saturating.
- `event_init_show_number` indexes `g_game_state.hand.cards[]` with a caller-supplied index — the
  pre-existing `-1` with `EVENT_CARD_LOCATION_HAND` from `events_actions.c:530` reads one before the
  array. Not touched here; the new suite case uses the joker location to stay inside the array.
- The `chips2` sample's decoded size is not re-measured in this record: the archive is a licensed
  copy that is not in the repo (`Balatro V0.11/game.love`), and #1485's table already covers the
  family's memory on the measured machine. The popup path adds no PCM of its own — the sample
  decodes exactly as `chips1` does, through the same loader.
- `docs/STATUS.md` is untouched: its "Free and ready: #1549" line sits in a section the page itself
  dates (`checked 2026-09-18`) and its generated figures are compared against a stamped sha
  (`doc-status.py --check`), so a hand edit there would need `make status` and a fresh stamp for
  prose this record already owns. The line is stale from the moment the branch lands, which is the
  rot #1561 moved the *figures* out of — the judgement lists are still hand-typed.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
