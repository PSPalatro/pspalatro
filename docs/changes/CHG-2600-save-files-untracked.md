---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2600-save-files-untracked

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-26 |
| Last updated | 2026-10-26 |
| Owner | build agent |

## Context

`c4494fc8` (the #2583 golden-scope fix) committed `highscores.dat` (177 B) and
`profile1.dat` (1441 B) — two runtime save files that were sitting in the worktree,
not sources the change meant to add. The host suites write and delete those same
names, so the pair was wrong twice over:

- `tests/unit/test_save_load.c` calls `remove("highscores.dat")` as part of its
  fixtures, so every suite run that reaches it leaves `D highscores.dat` in the tree.
  A `git add -A` at the wrong moment commits the deletion, and `git commit -a` does
  it without asking.
- `scripts/gates/edit-gate.sh` runs `./tests/unit/<suite>` from the repo root, so a
  tracked-then-deleted pair appears in the diff of a run the gate itself caused. The
  gate reported both as a **coverage gap** (exit 3, "linked by no host suite") — a
  false verdict that cost a gate run on 2026-10-26 while PR #2598 was opened.

`.gitignore` covered `tests/unit/*.dat` only, so the root-level cwd was open.

## Approach

Tracking is the bug, so the fix is in the index and the ignore rules — not in the
tests. `test_save_load.c`'s `remove()` calls are correct: the suite is supposed to
own its fixtures, and deleting a runtime save is exactly what the fixture should do.
Changing the test to spare a file that is only there by accident would leave the
accidental file in place and hide the next one.

- `git rm --cached highscores.dat profile1.dat` — history keeps `c4494fc8` intact,
  the files stay on disk for anyone mid-run.
- `.gitignore` gains a root-anchored block naming every save a suite writes into its
  cwd: `save.dat`, `highscores.dat`, `collection.dat`, `challenges.dat`,
  `profile[1-3].dat` (`PROFILE_COUNT` is 3), `settings.ini`, and their `.bak`
  siblings (the recovery-path tests rename into `.bak` before restoring). Anchored
  with a leading `/` because `assets/settings.ini` **is** a tracked fixture — an
  unanchored `*.ini` would swallow it.
- `tests/unit/*.dat.bak` and `tests/unit/*.ini` join the existing `tests/unit/*.dat`
  so the `make -C tests/unit run` cwd is covered for the same set.
- History was checked for the same accident beyond the pair:
  `git log --all --diff-filter=A --name-only -- '*.dat'` returns exactly
  `highscores.dat` and `profile1.dat`, both from `c4494fc8`. No other save was ever
  tracked.
- `tests/gates/path-map.overlay.toml` now maps `.gitignore`. Without it the fix for a
  false coverage gap produced another one: `.gitignore` is a root-level file no prefix
  reaches, so `resolve_paths.py` scored it `gap=1` and the edit gate answered exit 3
  for a change that cannot move a frame or a suite.

## Tasks

- [x] `git rm --cached highscores.dat profile1.dat`; the files stay on disk
- [x] `.gitignore` covers the root save set (anchored) and the `tests/unit` cwd
- [x] history audited for other accidental `.dat` saves — only `c4494fc8`'s pair
- [x] `.gitignore` mapped in the path-map overlay so the gate judges, not gaps
- [x] `test_save_load.c` untouched

## Verification

All 116 host suites were built and run **from the repo root**, which is the cwd
`scripts/gates/edit-gate.sh` uses (`./tests/unit/<suite>`), so the save files landed
where the tracked pair used to land:

- [x] `git ls-files | grep -E '\.dat$'` → no output
- [x] all 116 suites run from the root: `SUITES total=116 fails=0`
- [x] `git status --porcelain` empty after that run; the one leftover save
      (`challenges.dat`, 28 B) is now ignored rather than tracked
- [x] the save-writing suites (`test_save_load`, `test_stats`, `test_challenges`,
      `test_events_actions_*`) run again on the committed tree: status empty before
      **and** after
- [x] `make edit-gate` → `verdict: ok — 0 suite(s)`, exit **0**, no coverage gap

## Context sync

- [x] No — change is internal, no context update needed

## Notes

`make -C tests/unit run` cannot complete on this branch's base (`fa645f40`), for
reasons that predate this change and reproduce on a pristine `fa645f40` tree:

- `test_blinds_builder` does not compile: `e0d1abb1` used `PANEL_BLIND_W` without
  including `ui/panel_rects.h`, and `c4494fc8` had already removed that header from
  `global.h`. The one-line fix is `cade8b89` on `feat/2554-locks-and-drop` (PR #2598)
  and is not on `main` yet. The suite runs above were taken with that line applied
  temporarily and reverted before the status checks; it is not part of this change
  and this branch does not duplicate it.
- `check-check-family` fails on `scripts/session-start.sh:298: SUMMARY_PARTS[*]:
  unbound variable`, and `check-golden-json-style` reports 2 failures. Both were
  reproduced on the extracted `fa645f40` tree, so `make -C tests/unit run` (which
  aborts before the suite loop when `check-phase` fails) is not a usable verdict
  here either way. The suites were therefore run directly, from the root — the part
  of the run that owns the save files, and the part this change is about.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
