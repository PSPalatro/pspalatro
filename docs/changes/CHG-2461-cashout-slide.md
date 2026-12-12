---
type: doc
status: done
area: ui
tags: [change, ui, animation, cashout, 841, 2461]
---

# CHG-2461-cashout-slide

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

`docs/audit/COMPONENTS-643.md` finding **C12** (dated 2026-08-06, inheriting a
`#645` note) reported that the cashout bottom-sheet's `anim_off_y` maths was "not
wired". Re-verified against `github/main` at `1d196a8f`, the finding still
reproduces, but not in the words the audit used:

- **The tween *was* driven.** `CASHOUT_RISE` (`src/events_actions.c:411-452`) sets
  `cash_out_panel_y = 100` and schedules `event_add_interpolate_value(&…, 100, 160, 24)`,
  i.e. 24 frames (0.4 s) to the settled 160. `ui_cashout_draw()` reads it every frame.
- **The write went nowhere.** The offset was assigned to `root->anim_off_y`, and
  `root` is the screen's `UI_ZSTACK` (`.no_fill = true`). `anim_off_y` is a *per-node*
  draw offset: `ui_draw()` adds it to the node it is set on, and `ui_layout()` positions
  children at absolute coordinates, so a container's offset is never inherited. The only
  thing the write moved was `root`'s own scissor rect — at offset −60 the sheet was
  drawn exactly where it settles, with the frame clipped from y=212 down.
- **The sign was inverted.** The documented formula was `y - 160`, a *drop* from above
  (start offset −60, panel top off screen) — against the stage's own name
  (`CASHOUT_RISE`), `#841`'s acceptance ("restore a 20-30f panel rise") and spec §5
  ("Panel slide-in from bottom"). The formula was never executed, so nothing caught it.

The reference game has no such sheet to copy: in `Balatro V0.11`'s archive,
`G.FUNCS.cash_out` (`functions/button_callbacks.lua:2855`) is a button in the score
panel, and no panel slides. The port's own prose is therefore the specification.

## Approach

Two changes, both in the one draw path that owns the sheet:

1. **Stamp the panel, not the root.** A new `ui_offset_subtree_y()` (`src/ui/ui.c`,
   declared in `src/ui.h`) walks a subtree depth-first and assigns `anim_off_y` to every
   node. `ui_cashout_draw()` finds the `content` node and stamps it; the backdrop and the
   sidebar are siblings and stay put. Assignment (not accumulation) means the settled
   frame writes 0 and clears the residual. This is the rule `endgame.c` already applies
   inline for `#842`, stated once and made testable — `ui_cashout.c` is in no host suite
   (its draw path needs the licensed archive), `ui.c` is.
2. **Rise, not drop.** The offset is `160 - y`, so the sheet starts 60 px below its
   settled position (bottom edge past the screen) and rises to 0 over the 24 frames
   `#841` already schedules. Clamped at both ends. The direction follows the name,
   `#841` and spec §5; the `y - 160` formula in spec §2.4 was corrected with it.

Documentation corrected where the fact lives: spec §2.4 and §6 (the formula),
`docs/design/animation-timing.md` (the rise's duration and curve: 24 frames, linear
because `EVENT_INTERPOLATE_VALUE` is a bare `lerp`), and the C12 audit row.

## Tasks

- [x] Re-verify C12 against current `github/main` (tween driven; offset written to a no-fill root; sign inverted)
- [x] Reproduce empirically at a pinned mid-slide driver: the old build's panel top stays at y=22 regardless of the driver
- [x] Add `ui_offset_subtree_y()` + declaration, and a host case in `test_ui_tree.c`
- [x] Apply the offset to the cashout `content` subtree as `160 - y`
- [x] Correct spec §2.4/§6, `animation-timing.md` §1/§2/§4 and the C12 audit row
- [x] Re-record the `cashout` golden (frame byte-identical — see Verification)

## Verification

- [x] `make` (PSP build) — exit 0
- [x] `make -C tests/unit test_ui_tree` — exit 0, including the new case
      `PASS: slide offset reaches the whole panel subtree, not its siblings`
      (root gets the offset, a child row gets it, a sibling keeps 0, and a second
      call with 0 clears it)
- [x] `make -C tests/unit run` — exit 0
- [x] `make pre-merge-check` — exit 0 (build, host suite, asset and static-analysis gates)
- [x] **The defect, measured on device.** A throwaway build pinned
      `cash_out_panel_y = 100` in the render-test cashout preset (the shipped preset
      pins 160), captured headless, and the panel's grey-fill bounding box compared
      with the committed golden:

      | build | panel fill bbox (y) | reads as |
      |---|---|---|
      | settled (driver 160), either build | 22–231 | the golden |
      | **old** code, driver 100 | 22–212 | panel did not move; bottom clipped |
      | **new** code, driver 100 | 82–271 | panel raised 60 px, bottom past the screen |

      The old build's top edge is unchanged at 22 — the only difference is the scissor
      clip at 212. The new build moves the whole sheet, title included, which is the
      rise. The experiment reverted both edits; `build/` is gitignored.
- [x] **The golden cannot see this change, and does not pretend to.**
      `make golden-update GOLDEN_UPDATE_ARGS='--screens "cashout:7"'` left
      `cashout_frame_120.raw` at `e2546c6f62c32…` — byte-identical to the previous
      anchor. Two independent reasons: the dump fires at frame 120 while the rise is
      24 frames, and the render-test preset pins the driver at its settled value 160.
      This was already recorded in CHG-1604 §"What this golden can and cannot see";
      the mid-slide capture above is the evidence the golden cannot supply.

## What I did not establish

- **Whether the inverted sign was intent.** The only statement of the mapping was
  spec §2.4's `y - 160`, which is a drop; the name, `#841` and §5 say rise. Both cannot
  hold, so one had to be chosen. I chose the prose because it is what a player is told
  the screen does, and because the drop's negative offsets collapse through the scissor
  stack (a container offset above the screen draws none of its fill). If someone
  actually wanted the drop, it is a one-line change back and spec §2.4 then needs §5
  re-worded too.
- **No interactive PPSSPP play-through.** Verification is a headless capture at a
  pinned mid-slide driver plus the settled golden; nobody watched the 24 frames run in
  the emulator menu.
- **The negative-offset scissor pathology is not fixed.** A container whose `anim_off_y`
  is negative pushes a scissor rect above the screen and its fill disappears (observed
  during the experiment). The rise never uses negative offsets, and the other negative
  `anim_off_y` users are leaf labels (booster's `-8`), so nothing current trips it — but
  `ui_draw()`'s scissor push does not clamp `dy`, and that is a separate latent bug.

## Context sync

- [x] Yes — updated:
  - [x] `docs/design/specs/cashout.md` §2.4 and §6: the offset formula is `160 - y`
  - [x] `docs/design/animation-timing.md` §1, §2 and §4: the rise is 24 frames (0.4 s), linear, and it is the cash-out screen's entrance
  - [x] `docs/audit/COMPONENTS-643.md` C12: marked resolved with the two real defects
- [x] `docs/project/CONTEXT.md`, `REFERENCES.md`, `WORKFLOWS.md`, `ARCHITECTURE.md`: no change — no key path, command or layer moved; `ui_offset_subtree_y` is a `ui.c` helper beside `ui_find_by_name`

## Notes

- The audit's citation (`ui_cashout.c:271-276`) had drifted; the write was at `:366` on
  `1d196a8f`. The finding it named was real, which is why this record re-states the
  mechanism rather than closing the issue as stale.
- `endgame.c` still carries its own copy of the subtree walk for `#842`. It is the same
  rule and could call `ui_offset_subtree_y()`; left alone here so a slide fix does not
  also touch the run-end panel's settle guard.
- `anim_off_y`'s per-node semantics are now written down in `ui.h` at the helper. That
  is the trap: a container that "obviously" moves its children does not.
- The root's stale `anim_off_y` is no longer written, so the accidental bottom-of-screen
  clip that the broken code applied during the rise is gone with it.

## See Also

- [[docs/changes/CHG-1604-cashout-golden|CHG-1604]] — the cashout golden, and why a
  frame-120 capture cannot witness the rise
- [[docs/design/animation-timing.md|Animation Timing Spec]] — the canonical durations
- [[docs/audit/COMPONENTS-643.md|COMPONENTS-643 audit]] — finding C12
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
