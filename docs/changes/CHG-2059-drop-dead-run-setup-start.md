---
type: doc
status: done
area: project
tags: [menu, substages, cleanup]
---

# CHG-2059-drop-dead-run-setup-start

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

#2059 asked whether `GAME_SUBSTAGE_MENU_RUN_SETUP_START` (substage 3 of
`GAME_STAGE_MENU`) is a screen a player ever sees, or dead state. It appeared
zero times in `src/main.c` — no `RENDER_TEST_SCREEN` arm, no golden — leaving it
as the one orphan in #2022's accounting.

It is **dead state**. Three findings, in the order they were established:

1. **Nothing writes it.** Seventeen distinct constants are assigned to
   `sub_stage` across `src/`; `RUN_SETUP_START` is not one of them. The only
   write in the whole repository was `tests/unit/test_input_menu.c:967`, a
   hand-set value used to exercise the input handler.

2. **Upstream Lua has no such state.** `grep -rn 'RUN_SETUP_START'` over the
   unpacked Balatro source returns **0** hits. The identifier does not exist in
   the original; the C enum is a port invention, not an incomplete port.

   The behaviour it was presumably describing is a *transition*, not a screen.
   `G.FUNCS.start_run` (`functions/button_callbacks.lua:2901`) enqueues a wipe,
   calls `delete_run`, then `G:start_run` immediately — there is no intermediate
   state to render. The countdown beat in this port is
   `GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS`, already armed with its own slot.

3. **The C port already treated it as an alias.** All four production
   references route it to the same builder and input handler as `RUN_SETUP`
   (`game_draw_run_setup()`, `game_input_update_run_setup()`); none dispatched
   anywhere different.

Per the #2022 correction, absence of a write was not treated as conclusive on
its own — that reasoning is what made all 22 `UI_SCREEN_*` look dead when they
are live via a table-driven registry. Checked and ruled out: `ui_screen.c:180`
only reads, and menu substages dispatch by integer comparison rather than
through any registry, so no init path, save restore, or debug entry can
synthesise substage 3. For `GAME_SUBSTAGE_MENU_*` a write *is* required for
reachability.

## Approach

Delete the enum value and its four dead references, plus the test that wrote it.

Explicitly **not** arming a render slot or capturing a golden: that would
manufacture a screen Balatro does not have, and the frame would be a
byte-identical duplicate of `RUN_SETUP` — the same defect class #2038 is fixing
on the other nine substages.

No runtime consequence, so no golden and no `PSPalatro-archive.love` needed.

## Tasks

- [x] Remove the enum value from `src/game_types.h`
- [x] Drop the peer checks in `menu.c` (`menu_substage_replaces_menu`, draw
      dispatch), `ui_screen.c` (`cur_run_setup`), `input_menu.c` (dispatch and
      CROSS exclusion)
- [x] Remove the test that wrote the value, and the two tests that asserted on it
- [x] Update the `docs/ARCHITECTURE.md` stage table
- [x] `make -C tests/unit all` green; PSP `make` green

## Verification

- [x] Build passes (`make clean && make`) — exit 0, `pspalatro.elf` + `EBOOT.PBP`
- [x] Tests pass (`make -C tests/unit all`) — exit 0
- [x] Visual verification — not applicable; no frame can change, as no reachable
      state selected the removed value

`grep -rn RUN_SETUP_START src/ tests/ docs/ARCHITECTURE.md` → no hits.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [x] `docs/ARCHITECTURE.md` (stage/sub-stage table)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

`CHG-1434-*` and `CHG-2046-*` still mention `RUN_SETUP_START`. Those are
historical records of what those branches did at the time and are left untouched
— a change log is not rewritten when the code it describes changes.

The test removed with the value asserted that a leaked CROSS on
`RUN_SETUP_START` stays on the menu. It existed only to cover the guard being
deleted; its remaining half — the same assertion for `RUN_SETUP` — is retained,
so the leak-guard coverage itself is not lost.

Scope note: this deletes a value. If the port later intends to *diverge* from
upstream and add its own run-start confirmation screen, substage 3 would need
re-adding as a reserved slot. Nothing in the current code or docs suggests that
intent, and no roadmap was consulted, so the deletion is the reading the evidence
supports.

### Follow-up: this record's INDEX row was duplicated on `main`, and how it healed

Merging #2090 (the #2054 invariant guard) put this record's row into
`docs/changes/INDEX.md` a second time, at lines 387 and 390, which turned
`main`'s Docs Gate red:

```
[FAIL] docs corpus: 1 problem(s)
  · duplicate row: docs/changes/INDEX.md names
    CHG-2059-drop-dead-run-setup-start.md twice (lines 387 and 390)
    — a record has one row
```

Cause: #2080 added the row when it merged; the #2054 branch was then rebased
onto `main` and force-pushed, and that rebase carried #2059's row along with it.
Both rows were byte-identical, so nothing about the change itself was lost.

**Resolved by #2079 merging (#319f092a).** #2033 also touched `INDEX.md`, and
its merge resolved the hunk by keeping a single #2059 row — so no separate fix
was needed, and a pristine clone of `main` now reports 125 documents reachable
with every link resolving. This note is the only trace of the episode, kept
because the row is *this* record's and a future rebase touching `INDEX.md`
should know a second copy once existed here.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]