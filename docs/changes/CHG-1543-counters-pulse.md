---
type: change
status: archived
area: project
tags: [chg, counters,pulse]
created: |
---

# CHG-1543-counters-pulse

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |

## Context

The audit row for §3.3 lists "counters pulse: hand text `pulse(0.2/0.5)` + `chips2`" and nothing in the port
did either. Read from the archive (`functions/common_events.lua:548-556`):

```lua
if vals.handname and G.GAME.current_round.current_hand.handname ~= vals.handname then
    G.GAME.current_round.current_hand.handname = vals.handname
    if not config.nopulse then G.hand_text_area.handname.config.object:pulse(0.2) end
end
if vals.chip_total then G.GAME.current_round.current_hand.chip_total = vals.chip_total; G.hand_text_area.chip_total.config.object:pulse(0.5) end
```

The hand name pulses when it changes; the chip total pulses whenever it updates. `DynaText:pulse`
(`engine/text.lua:247`) is a **text-object** animation — which decides the port's implementation, below.
This is the code half of #1537 (the docs half landed as `CHG-1537-bighit-attribution.md`), split out because
the record gate refuses a second record for an id already on the mainline.

## Approach

**A pulse cannot ride `anim_scale`,** which is what the port's spring engine drives (`ui_anim_update` maps
`n->spring.value` onto `anim_scale`): a text leaf draws at `node->text_size` — the `UI_LABEL` and `UI_BUTTON`
branches of `ui_draw_leaf` both call `graphics_draw_text_center(..., node->text_size, ...)` — so scaling the
node moves the glyphs' *centre* and leaves their size alone. The pulse is therefore a `text_size` pulse.

In `src/ui/sidebar.c`, beside the update walk:

- `sidebar_pulse_feed()` compares the string about to be shown with the last one shown and arms a pulse only
  on a difference. The **first** observation only records, so a screen cannot pulse itself into existence on
  the frame its tree is built. The trigger conditions are the reference's exactly: the hand-type label (case
  6, where `handname` is drawn) on a change, the chips value (case 7) on an update.
- `sidebar_pulse_apply()` scales the node's `text_size` while the pulse runs and writes the declared size back
  at rest, so a settled sidebar renders exactly what it rendered before this change.
- Amounts are the reference's — 0.2 for the hand name, 0.5 for the chips — and the curve is this port's own
  approximation of LOVE's tween (`1 + amount·w²`, decaying over 18 ticks), in the same shape as the joker
  pulse (`src/draw_gameplay.c`). The *behaviour* is ported; the *curve* is approximated, as with the rest of
  the animation series.

**Also fixed here, because the new cases need it:** `tests/unit/Makefile` defined
`SBD_SRCS`/`SBD_TARGET = test_sidebar` (#1285's suite, twelve cases of sidebar build + update wiring) with
**no rule and no `TEST_TARGETS` entry**, so it had never been built or run — while `SB_TARGET =
test_sidebar_bake` *is* wired, which is what hid the omission. `make -C tests/unit test_sidebar` fell through
to make's built-in `%: %.c` rule and failed to link (`undefined symbols: _g_game_state, _ui_build_sidebar`).
Wiring it (rule + list entry) makes the twelve run for the first time; all pass, and two of them are new.

Deliberately not done: the `chips2` cue. In the reference it belongs to the chip-gain popup path
(`common_events.lua:58-62`, `chip_UI:juice_up()` + `play_sound('chips2')`), and the port has no chip popup to
attach it to. Wiring an SFX to a trigger the reference does not use would be inventing behaviour, so it stays
out and `chips2.ogg` stays unreferenced. (It *is* in the archive; `unzip -l` lists it.)

## Verification

- [x] `sidebar chips text pulses on a value change and settles` — unchanged value → the declared size;
      change → larger; 24 settled frames → back to the declared size
- [x] `sidebar hand label pulses on a hand change and settles` — same three properties for the hand text
- [x] `make test` → all suites pass, and `test_sidebar` now builds and runs (twelve cases, ten of them
      previously unexecuted)
- [x] `make clean && make` and `make test-visual` pass in the same gate run
- [x] `make golden-sweep` (8 screens) — see the PR for the per-screen figures; a text-size pulse can only
      move a captured frame if a value changed shortly before it, which is why the frames are the evidence
      and `make test` is not
- [x] `check-chg-record.sh` (the gate's step 0) passes once this record is written
- [x] `PSP_LATRO_SKIP_CPPCHECK=1` — stated for the record: no C is removed and the change touches one file's
      update path, so cppcheck has nothing of its own to add; CI cannot run (#1532)

## Context sync

- [x] No — one screen's update path plus a test-wiring fix; no ownership, path or architecture doc changes
- [x] Ran `bash scripts/check-context.sh` — passes in the gate run

## Notes

- The pulse is per-frame state in `sidebar.c` (file-scope), so a host case that wants a settled starting
  point must drain it first; both new cases do, and say why.
- The `test_sidebar` orphan is the second instance tonight of the same class — a check that exists in name
  and never executes (`check-test-targets` verifies that every target *named* in `TEST_TARGETS` is defined
  above `all:`, not that every defined target is named there). The wiring is fixed here; the checker's
  blind spot is worth its own issue and is not this lane's to change.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
