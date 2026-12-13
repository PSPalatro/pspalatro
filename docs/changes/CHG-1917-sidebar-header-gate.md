# CHG-1917-sidebar-header-gate
type: code
status: done
area: ui
tags: [sidebar, blinds, cashout, hud]
---

# CHG-1917-sidebar-header-gate

| Field | Value |
|-------|-------|
| Created | 2026-09-28 |
| Last updated | 2026-09-28 |
| Owner | build agent |

## Context

The sidebar's top band has three mutually exclusive occupants: the blind badge,
name and "score at least" while a blind is **active**; the shop sign in the shop;
and nothing on blind select or cashout. The like-for-like swap between the first
two was already correct — `SIDEBAR_SHOP` builds the sign box and no other variant
builds it, and the non-shop variants build the blind box and no shop variant does.

What was wrong was the third state. The gate was

```c
bool in_run = (g_game_state.stage_state.stage == GAME_STAGE_INGAME);
```

and its comment (old `sidebar.c:445-449`) reasoned that cashout "shares the
in-game header (spec §3)". Cashout is warped to `GAME_STAGE_INGAME` +
`GAME_SUBSTAGE_INGAME_WON` (`main.c:594`) — **the same stage/substage pair as
ordinary post-hand in-game** — so the gate was true there and the header box drew
over a screen the original leaves empty. Blind select was correct, but by
accident: it is `GAME_STAGE_BLINDS`, so the stage test excluded it for a reason
unrelated to the actual rule. That accident is why the defect survived a spec
that already stated the intended behaviour.

The reference gates on the thing itself (`button_callbacks.lua:125-131`):

```lua
if G.GAME.blind and (G.GAME.blind.name ~= '' and G.GAME.blind.blind_set)
then G.GAME.blind.states.visible = true
```

`blind_set` is the discriminator: blind select holds candidates but no active
blind, and cashout has already beaten the one it had. Neither is an active blind,
so both are blank.

## Approach

Gate on "a blind is in play" rather than on stage. The port's nearest equivalent
of `blind_set` is `GAME_SUBSTAGE_INGAME_PICK_HAND` — the one in-game substage
that is not the cashout panel `ui_cashout_draw()` draws from (`ingame.c:854-863`).
`in_run` keeps its name and stays a single flag because it drives **layout** as
well as visibility (the header box has its own geometry, and the blind-select
prompt is positioned differently); a hidden box should not be laid out.

Hiding the box is **not sufficient on its own**, and this was the part the tests
did not catch. Nodes `ud 3` and `ud 4` are shared between two roles: they carry
the in-run header rows (blind name, target score) when `in_run`, and the
blind-select "Choose your / next Blind" prompt when not. They were left visible
whenever `!in_run`, so cashout — where `in_run` is now false — would have shown
the **blind-select prompt** rather than nothing. The prompt is now gated on the
blind-select screen specifically. Found by looking at the re-recorded frame.

The `sidebar.c` build comment still said "in-game + cashout" for those rows; that
text is corrected rather than left to mislead the next reader, as the stale
`37x19 at y=172` comments nearby already had.

## Tasks

- [x] Re-gate `in_run` on an active blind (`stage == GAME_STAGE_INGAME && sub_stage == GAME_SUBSTAGE_INGAME_PICK_HAND`)
- [x] Gate the `ud 3`/`ud 4` prompt on the blind-select screen so cashout is fully blank
- [x] Correct the two comments that asserted cashout shares the in-run header
- [x] Extend `test_sidebar_ingame_header_is_the_hud_blind_box` with a cashout arm
- [x] Make the in-game arm's `sub_stage` explicit rather than inherited
- [x] Re-record the `cashout` golden
- [ ] **Not here:** the transition between the three occupants. Raised as a
      separate issue — the two occupants are built by different tree shapes
      (`ui_vbox` + `expand_h` for shop, `ui_zstack` otherwise), so the swap needs
      a single owning container before it can animate as one slot.

## Verification

- [x] Build passes (`make EBOOT.PBP`, rc 0)
- [x] Tests pass (`make test`, rc 0, 1309 pass / 0 fail)
- [x] Test bites: the new cashout arm aborts (exit 134) against the old
      `stage`-only gate **and** against the old `!in_run` prompt gate. The first
      mutation tried (`stage != GAME_STAGE_INGAME`) did *not* fail and was
      discarded — it was not the behaviour that was broken.
- [x] Visual verification: before/after crops of the cashout sidebar compared at
      3x. The header box, badge, "Score at least", target and reward are gone
      and the top band is blank; the vision pass also caught the "Choose your
      next Blind" leak that became the second half of this fix.
- [x] Golden: `cashout` re-recorded on its own, `2764d50b` -> `04354be0`.
      7729 changed pixels, **7611 in the sidebar top band, 0 outside the
      sidebar** — nothing else on the screen moved.
- [x] All 11 screens still pairwise distinct (`make golden-update` distinctness check)
- [x] Anchor is `github/main`'s tip, so it is reachable before and after merge

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- **The accident is the lesson.** Blind select was right for the wrong reason and
  cashout was wrong for the same reason, one screen apart. A gate that is
  correct by coincidence is not a gate: it will be "fixed" by the next person who
  changes the stages, in whichever direction their test happens to cover. The
  test now states the rule (`GAME_SUBSTAGE_INGAME_WON` is blank) rather than the
  stage.
- The in-game arm of that test previously passed only because an **earlier test
  in the same binary** left `sub_stage` at `GAME_SUBSTAGE_INGAME_PICK_HAND`. It
  never stated the precondition it depended on, so it would have kept passing
  under a gate that ignored the substage — the exact defect being fixed. It now
  sets the field itself.
- Mutations that do not fail are worth as much as ones that do: the first
  attempt to falsify the new assertion (`stage != GAME_STAGE_INGAME`) passed,
  which said the assertion was not yet testing the thing I thought. The second
  (`!in_run`) reproduced the real pre-fix behaviour and aborted.
- Reference geometry for the follow-up work, established here and not recorded
  anywhere else: `G.TILESIZE = 20` reference px per UI unit, window 960x544
  against the PSP's 480x272, so **1 unit = 10 PSP px** and the reference sidebar
  (`minw = 4.5`) is 90 ref px / 45 PSP px. The port's is 126px — deliberately
  wider (9.4% of width in the reference, 26.3% here), because 45px cannot hold
  two tile columns and legible text on a 480px screen. **Compare the reference by
  ratio, never by absolute pixels.**

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
