# CHG-1858-eboot-icon-assets-path
type: doc
status: done
area: project
tags: [build, makefile]

| Field | Value |
|-------|-------|
| Created | 2026-09-27 |
| Last updated | 2026-09-27 |
| Owner | build agent |

## Context

`make EBOOT.PBP` failed on any clean checkout of `main`:

```
ERROR: Could not open the file. (ICON0.PNG)
make: *** [EBOOT.PBP] Error 255
```

`fd1ccbd1` ("chore: clean up root directory") moved the EBOOT images into
`assets/`:

```
ICON0.PNG => assets/ICON0.PNG
PIC1.PNG  => assets/PIC1.PNG
```

but `Makefile:384-385` was left pointing at the repo root:

```make
PSP_EBOOT_ICON = ICON0.PNG
PSP_EBOOT_PIC1 = PIC1.PNG
```

`build.mak`'s `$(PSP_EBOOT)` recipe passes those values straight to
`pack-pbp`.

The break stayed hidden because every long-lived working checkout carries an
**untracked** root copy of both files, left over from before the move —
confirmed in at least `wt-1769` and `PSP-latro-1855b`, which report them as
`??` under `git status --porcelain`. A fresh clone or a fresh worktree has
neither, and cannot build at all.

The build was therefore only reproducible on machines that already carried the
stale copies — the opposite of what a build is for, and it made every
`make golden-*` target (each of which builds an EBOOT first) unusable from a
new worktree.

## Approach

Point both variables at `assets/`. The dev EBOOT rule (`Makefile:664`) uses the
same two variables, so the one change covers both pack paths.

## Tasks

- [x] Repoint `PSP_EBOOT_ICON` and `PSP_EBOOT_PIC1` at `assets/`
- [x] Prove a clean worktree builds with no root-level copies present
- [x] Record why it was hidden, so the next repo-wide move re-checks the Makefile

## Verification

- [x] Build passes from a clean worktree (`make EBOOT.PBP RENDER_TEST=1
      FRAMEBUFFER_DUMP=1 RENDER_TEST_SCREEN=2`)
- [x] No `ICON0.PNG` / `PIC1.PNG` at the repo root in this worktree

## Context sync

- [x] No — change is internal, no context update needed

## Notes

**This is a `main`-level build break, not a branch regression.** Anything
reading "the build is broken" as scoped to one branch is wrong: `github/main`
cannot produce an EBOOT from a fresh clone today.

The stale untracked copies in other checkouts are now dead weight — they mask
this class of break, so a worktree that still has them will keep building after
a future move reintroduces the same failure. Deleting them is the only way to
regain the signal; that cleanup is not done here, since those checkouts belong
to live sessions.

**Not verified:** the icons' on-screen appearance after the change. A wrong
path would surface as a missing XMB/PPSSPP icon rather than a build error, and
this change was verified by build success, not by looking at the icon.

## See Also

- [[docs/changes/CHG-1855-seed-before-render-test-presets.md]] — the change
  whose build surfaced this
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]