---
type: change
status: archived
area: project
tags: [chg, saved,input,zone]
created: |
---

# CHG-1433-saved-input-zone

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

**P3 slice S2 of the #1333 stack**, on #1420. Scoping the 25 automated-event writes (on #1433) found
they were not 25 decisions but one three-line pattern written eight times: remember the zone, blank
it to `-1` while the automation runs, restore it. It also found that the restore sites call the
`game_util_get_de…` helpers (S3's subject), and that `previous_input_focused_zone` — the
stage-transition save/restore — is the *same* concept implemented a second way, with an event-params
slot instead of a struct field. S2, S3 and D are therefore one mechanism with three callers.

This change establishes the mechanism and converts the first caller: the stage transitions.

## Approach

One slot, in `game_state.c`, replacing the struct field:

```c
void game_save_input_zone(void);
bool game_restore_input_zone(void);
```

Restore **consumes** the slot and returns false when nothing was saved, so a caller cannot assign a
stale value — which is what the field did. `previous_input_focused_zone` is deleted from
`game_types.h`, and the comment documenting the two-implementation arrangement is rewritten.

Three call sites move: `game_start_run()` and `game_go_to_stage()` save, and
`game_go_back_to_previous_stage()` restores. With that, the automated events' `params[0]` capture has
a target to move to, and the `-1` sentinel can be retired in the same mechanism rather than as a
separate convention.

## Tasks

- [x] `game_save_input_zone()` / `game_restore_input_zone()` over one declared slot
- [x] `previous_input_focused_zone` deleted; the stage-transition caller converted (3 sites)
- [x] Host guard: round trip, slot consumed, restore-without-save leaves the zone alone
- [ ] The eight automated-event handlers move from `params[0]` + `-1` onto the same slot
- [ ] `game_util_get_de…` returns intent instead of assigning state (S3 absorbed)
- [ ] `-1` retired; the explicit "no zone" state is the mechanism's

## Verification

| what | result |
|---|---|
| `test_save_restore_input_zone` (tests/unit/test_game_state.c) | save/restore round trip; the slot is consumed so a second restore reports nothing; a restore without a save leaves the caller's zone alone |
| `previous_input_focused_zone` in `src/` + `tests/` | 0 occurrences |
| `make test` | exit 0, **494 PASS / 0 FAIL**, all suites passed |
| `make` (PSP unity build) | exit 0, 0 errors |
| `git clang-format --diff` (22.1.8, CI's own command) | no differences |
| `make golden-test` | not run in this PR — see Notes |

## Context sync

- [x] No — internal plumbing; no file ownership, key paths or documented commands changed.

## Notes

- Deliberately the *bounded* half: three call sites, one field. The field's value and the slot's
  value agree on every current path; the one difference is that a restore with nothing saved now
  leaves the zone instead of assigning whatever the field last held — a case that cannot arise on
  the current call graph, and one the guard pins anyway.
- The `-1` sentinel is still in the automated events; it goes with their conversion, in this issue,
  so "no focus" ends up with one representation rather than three (`NONE`, `-1`, and a valid/empty
  slot).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
