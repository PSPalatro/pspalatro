---
type: change
status: archived
area: ui
tags: [chg, blind,chip,juice]
created: |
---

# CHG-1548-blind-chip-juice

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |
| Issue | #1548 |
| Related | #1539 (the warning this juices), #1537 (found it), #1494 (the migration this waited on) |

## Context

#1539 landed the pre-play boss warning but deliberately without the reference's sprite feedback:
alongside the warning text, `game.lua:2516` juices the blind sprite — `juice_up(0.05, 0.02)` — at the
moment the warning box is created (once per transition into the warned state, not per frame). It was
deferred because the sprite is the sidebar's blind chip (`ud == 2` in `src/ui/sidebar.c`) and the
position block that assigns that node's rect was the subject of #1494's layout migration; a scale
added inside it would have collided with an in-flight lane for a three-line effect.

That reasoning does not survive contact with the node. The chip is a `UINode` whose drawn size is
`rect × anim_scale` (`src/ui/ui.c`, the `UI_IMAGE` branch of `ui_draw_leaf`), so the kick is a write
to `anim_scale` — independent of where the rect comes from. It cannot collide with a migration that
moves rect assignment, and it needs no new state on the node. So this lands the juice without
touching the position block.

## Approach

- **One transition, and it is the existing one.** `src/util_boss.c` now counts entries into the
  warned state (`s_boss_warning_epoch`, bumped inside the `show && !s_boss_warning_active` branch
  that already sets the text, plays `chips1` and logs `boss_warning active_i=1`), exposed as
  `game_util_boss_warning_epoch()` (`src/game_util_api.h`). The sidebar compares that counter with
  its own last-seen value; it does **not** derive an edge from
  `game_util_boss_warning_active()`. That is what makes "one notion of entering the warned state"
  true by construction rather than by convention: there is exactly one place that decides an entry
  happened.
- **The kick is the port's existing juice curve, not a new one.** `juice_scale_mod(0.05, t)` — the
  §5.1 `juice_up` math every card kick already uses (`src/juice_math.c`, `moveable.lua:250-276`) —
  with the reference's amplitude, on the same 0.4 s duration and `G.TIMERS.REAL` time base
  (`g_real_time_sec`). The chip is a `UINode` rather than a `DrawObject`, so it cannot ride
  `event_add_juice()`; composing the same curve onto `anim_scale` is the whole of the difference.
- **Once, and at rest an exact identity.** A new epoch re-times the curve; the same epoch leaves it
  running; outside the window the function returns exactly `1.0f`, so a screen that never sees a
  warning draws the chip at the size it always did. Epoch 0 is "no warning has ever fired" — the
  state every screen boots in — and the first observation only records, so a screen cannot juice
  itself into existence (the rule `sidebar_pulse_feed` already applies in this file).
- **Reduced motion silences it**, as it does every other juice in the port (`moveable.lua:251` is
  what makes `juice_up` a no-op there, and what gates `event_add_juice`).
- **Magnitude, recorded rather than assumed.** The port's chip is a 10×10 quad (world 62,84 —
  spec §2's chip glyph in the score capsule), so the reference's 0.05 amplitude peaks at 1.05×:
  **+0.43 px** of drawn size, measured against the curve's own maximum, at the worst frame. That is
  the reference's number applied to this port's sprite, and it is small because the port's chip is
  small; the effect is 5% of the sprite either way. The reference's second input, the 0.02 rad tilt,
  has no draw path at this site: UI leaves draw as axis-aligned rects (`ui.c` draws the node's quad;
  only cards go through the rotated path), so this kick is scale only.

## Verification

- `tests/unit/test_ingame_screen.c` — the suite that already links `util_boss.c` — carries the two
  halves:
  - **The transition** (#11): the counter bumps on the entry, not while the state holds, not on
    leaving, and once more on a re-entry.
  - **The effect** (#12): the chip is at identity before any warning; identity at the entry instant
    (`sin(0)`); scaled up 0.03 s in and no larger than the reference's 0.05 peak; a held frame does
    not restart the curve (same instant ⇒ same value); identity again once the 0.4 s window has
    passed; a second entry kicks again; and reduced motion leaves it at rest.
- **Teeth check** (a green assertion on new code proves nothing on its own). Five mutants, each
  rebuilt and run: dropping `s_boss_warning_epoch++` → fails `test_ingame_screen.c:170`; re-arming
  the curve on every frame → fails `:201` (`mid > 1.0f` — a per-frame re-arm makes the kick
  invisible, which is what that assertion catches); removing the reduced-motion gate → fails `:236`;
  amplitude 0.05 → 0.5 → fails `:202` (`mid < 1.06f`); driving the scale from nothing → fails
  `:201`. After restoring, the suite passes again.
- `tests/unit/test_sidebar.c` does not link `util_boss.c`, so it stubs the counter at 0 (its
  existing `game_util` stub block), and `juice_math.c` is added to `SBD_SRCS`/`IG_SRCS` — the two
  suites that link `sidebar.c`.
- Golden screens are unaffected by construction, not by assumption: the kick requires a warned state
  (an active boss blind plus a selection the predicate rejects), and the dumped frames are neither;
  at rest the scale written is exactly `1.0f`, so the drawn quad is bit-identical.
- Full host suite, the per-file `make dev` build and the pre-merge gates as recorded on the PR.

## Notes

- **What this does not do.** The reference pairs the juice with `attention_text = true` on the
  warning box; the port's two lines are plain draws (#1539). Not in scope here.
- **The doc this closes a hole in.** `docs/animation-requirements.md`'s §3 row 3 carried the
  blind-sprite juice as unwired since #1537; a dated note there records that it landed, and the
  dated 2026-09-15 coverage audit gets a correction marker rather than a rewrite (the #1537
  precedent: a dated record is corrected, not edited).
- **#1494 is still open.** Its subject — moving `ui_update_sidebar_data`'s position literals onto
  `ui_layout` — is untouched by this change: the kick reads no rect and writes none.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
