# CHG-1924-sidebar-slot-transition
type: code
status: done
area: ui
tags: [sidebar, blinds, shop, animation, goldens]
---

# CHG-1924-sidebar-slot-transition

| Field | Value |
|-------|-------|
| Created | 2026-09-29 |
| Last updated | 2026-09-29 |
| Owner | build agent |

## Context

The sidebar's top band is **one slot with three mutually exclusive occupants**: nothing
on blind select, the blind widget (badge, name, "score at least", target, reward) while
a blind is active, and the shop sign in the shop. #1917 made all three *correct*; this
adds the **transition** between them.

The reference animates each drawn occupant in from an offset, both bonded to the same
anchor — which is what makes them read as one slot rather than two unrelated widgets:

- **blind widget** — `G.HUD_blind.alignment.offset.y = -10`, then at +0.05 s the name
  and reward hide, at +0.15 s they return with `pop_in(0)` (`blind.lua:113-136`);
- **shop sign** — `offset = {x=0, y=-15}` rising to 0, `major =
  G.HUD:get_UIE_by_ID('row_blind')` (`UI_definitions.lua:667-680`).

## The design decision: an epoch, not a stage delta

The reference keys its transitions to **events** — a hand completing, the shop opening.
Triggering on a stage change here would fire on every render-test warp in `main.c`'s
presets, so a captured frame would depend on how the harness reached the screen instead
of on what the screen is. That is a golden-stability risk, and it is avoided *by
construction* rather than by a test chasing a regression: a counter that only the real
transitions bump cannot be moved by a warp.

This is the mechanism the port already uses. `sidebar_blind_chip_scale()` reads
`game_util_boss_warning_epoch()` (`util_boss.c`), whose comment states the rule this
follows: *"this file never derives an edge from `..._active()`."*

Bump sites, both single chokepoints:

| transition | site |
|---|---|
| shop sign rises | `game_start_shop()` — `src/game_shop.c:627`; every path into the shop goes through it |
| blind widget drops in | `automated_event_cash_out()` — `src/events_actions.c:402`, the hand-completion event |

`ui_sidebar_slot_bump()` is called **before** `game_go_to_stage()` in the second site
deliberately: that function is also how `main.c`'s presets reach a screen, so putting
the bump inside the stage change would reintroduce exactly the bug the epoch avoids.

## Approach

- `s_slot_epoch` in `sidebar.c`, exposed as `ui_sidebar_slot_epoch()` /
  `ui_sidebar_slot_bump()`. Monotonic, never reset; 0 means "never fired", so a screen
  does not animate itself into existence on the frame its tree is built.
- `sidebar_slot_entry_offset()` returns the band's vertical offset: 0 at rest, easing
  to 0 from above while an entry is in flight. Gated on `g_settings.reduced_motion`,
  the same gate as every other juice in the port.
- Applied as `sb->anim_off_y` at the end of `ui_update_sidebar_data()` — that walk
  already owns the geometry of every node in the band, per frame, on all four screens.

**The entry is a single ease, not the reference's three beats.** The middle beat is a
visibility change on two labels and the last is a scale; both are things `text_effects`
already carries, so the movement is the only part needing expression. What is preserved
is what a player sees: the band arrives from above and settles.

The offset is expressed against the **band's own height**, not the reference's unit
count — 1 unit = 10 PSP px (`TILESIZE 20` at 960×544, halved), but the port's 126 px
panel is deliberately wider than the reference's 45 px, so 10 units is not a number to
copy. 0.25 of the 70 px header box reads as a drop without leaving the panel.

### A blocker that was not real

This issue originally claimed the shop's `ui_vbox` and the others' `ui_zstack` were
different tree shapes, so the occupants were not siblings and a single owning container
was needed first. **That was wrong.** All three containers honour `off_x`/`off_y`
identically (`ui.c:295` hbox, vbox, `ui.c:488` zstack), the shop's vbox already holds
the same absolutely-positioned nodes, and `ui_update_sidebar_data()` stamps 100 geometry
writes per frame anyway — so the geometry was already per-frame, which is the most
animatable arrangement there is. No container restructure was needed or made.

## Tasks

- [x] Slot epoch in `sidebar.c`, declared in `sidebar.h` and `externs.h`
- [x] Bump at `game_start_shop()` and at the hand-completion event
- [x] Entry offset with reduced-motion gate, applied via `sb->anim_off_y`
- [x] Host-side test: a warp moves nothing; a real transition displaces then settles
- [x] Weak stubs in `test_stubs.c` for the two targets that link the callers without `sidebar.c`
- [ ] **Not done:** the reference's two-beat reveal of the name and reward. It is a
      visibility + scale effect that `text_effects` can carry; the movement is what
      this lands. Worth doing as a follow-up, not as part of a movement change.

## Verification

- [x] Build passes (`make EBOOT.PBP`, rc 0)
- [x] Tests pass (`make test`, rc 0, 1327 pass / 0 fail)
- [x] **The test bites**: with the entry triggered by an occupant change regardless of
      the epoch — the exact warp-replay bug — the suite aborts (exit 134). A first
      mutation attempt did not reproduce the real behaviour and was discarded, as in
      #1917.
- [x] **Goldens unchanged**: `make golden-test` on `ingame:2` and `shop:3` both report
      `GOLDEN PASS` against the existing sha256s. A warp does not move the band, so no
      capture is perturbed — which is the property the epoch design exists to provide.
- [x] `make pre-merge-check` rc 0

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- **Two link fixes were needed** and are the interesting part of the diff:
  `test_automated_events` and `test_game_state` compile the calling files without
  `ui/sidebar.c`, so `ui_sidebar_slot_bump` was undefined. Weak stubs in
  `test_stubs.c` — the same treatment `game_go_to_stage` already gets there, and weak
  so `test_sidebar` still links the real one.
- A first cut of the test segfaulted rather than failing. The node pool
  (`POOL_CAPACITY 384`, `ui_pool.c`) returns **NULL** when exhausted, so the tree
  builds on a null root and the crash surfaces much later in an unrelated function.
  The root is now asserted up front. Worth knowing: pool exhaustion in this codebase
  presents as a segfault somewhere unrelated, not as an allocation failure.
- `ui_tree_destroy` takes `&root` in this suite, not `root` — the pointer to the local.
  Getting that wrong compiles cleanly and crashes on a stale value.
- The error this issue's premise came from is recorded on #1924 itself: three claims in
  this session were inferred from reading code and stated as established (the
  fabricated drift table, the #1494 dependency, and this blocker). The check is cheap;
  it comes first next time.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
