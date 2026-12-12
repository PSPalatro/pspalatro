---
type: change
status: done
area: ui
tags: [chg, screen,shake,default,test]
---

# CHG-1950-assert-shipped-shake-default

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

`CHG-1495-screen-shake-default.md` changed the `screen_shake` initialiser in
`src/game_state.c` from 1 to 5 and left one verification box unticked, saying why:
`test_shake` links the **weak** `g_settings` in `test_stubs.c`, so
`test_shake.c:37` — `g_settings.screen_shake = 5;` — is an *assignment*, not an
assertion. The suite proves the shake math for a slider value it supplies itself,
which is the right oracle and the wrong question: nothing checked that the value
**shipped** is the 5 the oracle is written against. Reverting the initialiser to 1
would leave every suite green.

## Approach

One assertion, in the suite that can actually see the value.

`tests/unit/test_game_state.c` already links `src/game_state.c` (it is in
`GS_SRCS`), so `g_settings` there is the real initialiser, not the `{0}` stub.
`test_shipped_screen_shake_default` asserts `g_settings.screen_shake == 5` and
runs **first in `main`**, before any case in the suite has written the field — the
ordering is load-bearing, since the field is mutable and the rest of the suite
touches `reduced_motion` and friends.

A preceding assert on `archive_file_name[0] != '\0'` is the tripwire for the
premise: it is the one field that distinguishes the real initialiser from the
`{0}` stub, so if this suite ever stops linking the real struct, it says so rather
than passing vacuously.

Deliberately **not** done: linking `src/shake_math.c` into this suite to re-assert
that 5 yields 1.5 px. `test_shake` owns that oracle already; adding a source to
`GS_SRCS` for a duplicate assertion is a new build path for no new coverage, which
this issue's scope excludes.

## Tasks

- Assert `g_settings.screen_shake == 5` in a suite that links `src/game_state.c`
- Run it first in `main`, before any case writes the field
- Add the tripwire that distinguishes the real initialiser from the weak stub
- Tick the unticked box in `CHG-1495-screen-shake-default.md`
- Negative control: revert the initialiser to 1, show the suite aborts, restore

## Verification

- [x] Negative control, measured: `src/game_state.c:24` set to 1 →
      `run-rc=134`, `Assertion failed: (g_settings.screen_shake == 5),
      function test_shipped_screen_shake_default`. Restored;
      `git diff src/game_state.c` empty.
- [x] The tripwire was tested in the direction it protects: dropping
      `src/game_state.c` from `GS_SRCS` does **not** silently degrade the suite to
      the stub — it fails to link (`_game_default_input_zone` undefined), which is
      the loud first line of defence. Recorded in the function's comment so the
      next reader knows the assert is the second, not the only, guard.
- [x] `make -C tests/unit test_game_state && ./test_game_state` → rc 0, prints
      `PASS: shipped screen_shake default is 5`
- [x] `make pre-merge-check`

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md`
  - [ ] `docs/project/REFERENCES.md`
  - [ ] `docs/project/WORKFLOWS.md`
  - [ ] `docs/ARCHITECTURE.md`
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

No behaviour change, no new build paths, no visual claim. The record's *other*
unticked box — that no golden frame can carry a shake event, because shake applies
only outside menu/shop/game_over/you_win — remains unticked and remains true; that
one needs a different kind of evidence than a host assertion.

**Incidental reproduction of #1947.** This branch is cut from `github/main`, which
does not yet carry #1951, so scaffolding this record with the shipped
`scripts/workflow/chg-new.sh` produced the malformed form: no opening `---`, the
title above the fence, a second H1 still holding the template's kebab-name
placeholder, and the stray `-e` — i.e. #1947's defect reproduced on demand by the
tool it is filed against, three lines before this text was written. The record
below was then written by hand in the corrected shape. That is the whole argument
for #1951 in one incident.

The stray `-e` above `## See Also` in `CHG-1495-screen-shake-default.md` is the
`scripts/add-see-also.sh` artifact traced in `CHG-1947-scaffold-frontmatter.md`,
not a hand edit, and is left alone here.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]