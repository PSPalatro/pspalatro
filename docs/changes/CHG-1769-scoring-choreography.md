---
type: doc
status: done
area: gameplay
tags: [scoring, ui, animation, playtests]
---

# CHG-1769-scoring-choreography

| Field | Value |
|-------|-------|
| Created | 2026-09-25 |
| Last updated | 2026-09-25 |
| Owner | owner |
## Context

Playing a hand on the PSP build produced a "squeeze" ripple rather than the
reference choreography: the hand should lay the played cards out on the table,
score them, then throw them off the table. The scoring *calculation* was
correct throughout — every defect here was presentation.

The defect turned out to be four separate faults, not one. They were found by
playing the build, not by reading frames: a still frame cannot show that five
cards were scored simultaneously, because "simultaneous" is a property of time,
and a single capture has no time in it.

1. A centre-out stagger in the hand arrange and in the played-hand setup made
   the cards arrive in a ripple.
2. The scored row and the played-hand row were both pitched at 50% of card
   width, so every card hid more than half of the one behind it.
3. The scoring count phase had **no per-card wait at all** — the stages between
   one card's chips and the next advanced on consecutive frames, so a five-card
   hand got all five kicks inside five frames (~80 ms) and read as one
   simultaneous score.
4. A dim was applied to non-scoring cards twice, once at setup and again when
   the scored row was laid out.
5. The scored row sent *every* played card up to the score zone, ignoring
   `selected`, so the whole hand rose together instead of only the scoring
   cards lifting. The 6-degree fan was likewise applied to all cards.
6. The `chips x mult = total` overlay sat in the middle of the play area,
   directly on top of the played and scoring cards, restating values the
   sidebar already displayed. Its 260x48 background panel outlived it, and
   the hand name and Level line that shared that area moved to the sidebar.

## Approach

- **Removed the stagger.** `event_init_arrange_cards` entity_event.c:679) and
  the played-hand setup no longer write `spring_delay`. Even spacing comes from
  the final positions, not from a delay; the old comment claimed the stagger
  prevented squish, but what it prevented was the cards arriving together.
- **Re-pitched both rows by real card width.** The scored row used
  `CARD_WIDTH * 0.5`; the played hand divided the whole `CANVAS_W` between the
  cards (`358/6 = 60px` pitch for 34px cards). Both now pitch by card width
  plus a gap, centred on the play area.
- **Spread both rows across the play area** with a blended stretch rather than
  a hard threshold, so spacing stays continuous as the card count grows.
- **Gave the count phase a per-card beat** — `SCORE_CARD_KICK_FRAMES` (14) plus
  `event_add_pop_up_card` on the card being counted, so each raise is
  individually visible. Gated on `reduced_motion` like the other waits.
- **Removed the per-card score floaters** for chips, mult and xMult, keeping the
  money floater, Ceremonial Dagger and joker "AGAIN".
- **Added `SCORE_SWEEP_PLAYED_CARDS`**, which retargets the played cards to
  throw-off positions and reuses the existing move/dissolve.

### Why the floaters were safe to remove

Each removed floater was checked for another readout before deletion, not
assumed redundant:

| Removed | Retained | Reason |
|---------|----------|--------|
| `+N` chips | `$N` money | wealth has no score readout anywhere else |
| `+N MULT` | Ceremonial Dagger | joker buff, no other readout |
| `xN MULT` | joker `AGAIN` | same |

At the time the floaters were removed, the other reader of the same values was
the `chips x mult = total` overlay in the play area — which #1769 then also
removed, since it sat on top of the cards. What carries all three values now is
the sidebar: score (`sidebar.c:752`), chips (`:785`) and mult (`:797`), each of
which **pulses on every update** (#1537, the reference's own feedback trigger).
xMult survives as the persistent `xMult: %.1f` widget (`sidebar.c:836`,
case 15) as well as folded into the mult. The per-card pop, chip burst and red
mult particles all remain, so the player can still tell *which* card scored.

### Known dead work

`hand_score_display.anim_chips` / `anim_mult` are still tweened every scoring
frame (`automated_events.c:207,242,285`) but **no longer have a consumer** — the
overlay was their only reader. They were left in place deliberately: six
references and two struct fields, cheap to keep, and the next thing that wants
a live running count will need them. Worth a cleanup issue if nothing does.

## Tasks

- [x] Remove the centre-out stagger from the hand arrange and played-hand setup
- [x] Re-pitch the scored row off real card width
- [x] Re-pitch the played-hand row off real card width
- [x] Spread both rows across the play area with a continuous blend
- [x] Add a per-card wait and raise to the scoring count phase
- [x] Remove the redundant per-card score floaters, keeping money/joker sites
- [x] Sweep the played cards off the table
- [x] Remove the duplicated non-scoring-card dim
- [x] Restrict the scored row to the scoring cards — `final_y` and the fan
      angle are now gated on `selected`, so non-scoring cards stay on the
      table. Ordering verified: `game_set_scoring_cards_in_played_hand`
      (events_score.c:181) re-marks `selected` *before* the scored row is
      arranged (events_score.c:233), so the gate is live rather than always
      false.
- [x] Remove the `chips x mult = total` play-area overlay **and** its 260x48
      background panel. The panel outlived its contents and became an empty
      dark box floating in the play area — the "overlay zone" — and it never
      framed the hand name either: with `font_22px` (lineHeight 21, base 16)
      at 1.2x the name's ink band is y=68.8..94, ~17px above the panel's
      y=86 top, and the name and Level line overlapped each other (94 > 90),
      so no panel height contained both. The panel is deleted rather than
      resized, because there was no correct size for it.
- [x] Move the hand name and Level line into the sidebar, in the empty band
      between the score capsule and the chips/mult pills (`sidebar.c` case 6,
      x=4..120, y=102..118). That node already existed, but its update walk ran
      only during `PICK_HAND`, so the label reverted to the static "Round
      score" caption the moment scoring began — exactly when the name matters.
      It now names the hand in any sub-stage, keeping the
      `base_chips+base_mult` preview (`Full House Lv2 30+2`).

      The first attempt put it in the *score row* (y=84, x=4, w=60) — the
      score value's own row, which forced the label down to 0.55 scale. The
      correct band is y=100..128, below the score capsule's 62x17 art and above
      the pills at y=128: clear by 2px above, 10px below, and the node ends at
      x=120 inside the 122px sidebar. At 116px wide, every realistic label draws
      at 1.0 except `"Five of a Kind Lv1 30+12"` (118px, 2px over), which the
      measured auto-fit drops to 0.95.
- [x] Auto-fit that label by *measured* width via `graphics_get_text_advance`
      — the same call the renderer uses (`ui.c:615`). Scaling by `strlen` was
      tried first and rejected: a digit is much narrower than a capital, so at
      those thresholds every realistic label overflowed a 60px box.

## Verification

- [x] Build passes (`make -j1 EBOOT.PBP`, `BUILD_EXIT=0`)
- [x] Unit tests pass — `test_events_score` 47, `test_score_floater_card` 4,
      `test_card_batch` 4
- [x] Full gate passes (`make -j1 check-dev-build`, `GATE_EXIT=0`)
- [x] Layout geometry checked numerically for hand sizes 1-14: pitch is
      monotonic (44 → 48 → 24), every row stays inside the play area, and no
      hand overlaps below 11 cards
- [x] `scoretest` golden re-recorded and hash-matched
      (`ad699d2d…` on disk vs recorded), with the frame verified as a real
      mid-scoring hand — 4,056 distinct colours, ink in both the scored row
      (y=68-136) and played row (y=170-238)
- [x] **Visual verification by playtest** — the acceptance test. The user played
      the deployed build at `PSPalatro-wt-1769` and reported the squeeze fixed
      ("Perfect this has now worked correctly"), the one-at-a-time scoring
      confirmed, and the spacing corrected. Still-frame measurement could not
      settle any of these: it cannot observe simultaneity, and a numeric
      detector on this frame produced a false "no cards" result because the
      `uint8` luminance arithmetic overflowed.

## Limits

- **11+ card hands still overlap.** Eleven 34px cards need 374px and the play
  area is 342px; they cannot be shown separated. Past 10 cards the gap tightens
  to fit. This is arithmetic, set by the sidebar width and card size, not a
  tunable.
- The scored row (`y=68`) and the played row's scoring cards (`y=75`) still
  share vertical space. This is pre-existing and matches the reference (scoring
  cards lift off the table, the scored row sits above), and the removal of the
  calculation overlay took the worst of the collision with it. Left alone
  because it was not reported.
- `SCORE_CARD_KICK_FRAMES` (14, ~230ms) and `max_pitch` (78) are aesthetic
  judgements made without a motion reference. Both are single numbers if the
  pacing or spread needs tuning.

## Context sync

No file-ownership or architecture changes. New render-test slot 11
(`RENDER_TEST_SCREEN=11`) plus `RENDER_TEST_DUMP_FRAME` plumbing in
`src/main.c` and the Makefile, and frame-number-aware golden naming in
`tests/integration/ppsspp_headless_smoke.sh`.
