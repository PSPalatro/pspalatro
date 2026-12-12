---
type: change
status: archived
area: build
tags: [chg, dev,perfile,build,gate]
created: |
---

# CHG-1589-dev-perfile-build-gate

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

`make dev` and `make profile` did not build on `main`:

```
$ make -j8 profile
...
   16 | #error "ui/sidebar.c must be included after ui/ui.c (see src/main.c) — its node helpers come from there"
make[1]: *** [build/profile/src/ui/sidebar.o] Error 1
make: *** [profile] Error 2
```

#1520 made the unity include order a compile-time fact: `ui/ui.c` defines `UI_UI_C_INCLUDED`
after its contents, `src/ui/sidebar.c` fails the build when the marker is missing. The
per-file dev/profile builds (`Makefile` `DEV_PERFILE` / `DEV_CFLAGS` → `build/dev`,
`build/profile`) compile every `src/**/*.c` as its **own** translation unit, where that marker
can never be defined — so the guard was unsatisfiable there by construction. The release unity
happens to include the two in the right order (`src/main.c:71` then `:73`), which is why every
release build stayed green.

Nothing built the per-file path: no CI job, no step in `scripts/pre-merge-check.sh`. The
breakage therefore survived from `8a33d199` unnoticed, and the two perf cards before this one
hand-rolled their own `-pg -O0 -g` unity build instead of using the documented harness
(t_d7ec44fc's Defect A, re-verified by t_ce29982b). First isolated as its own card here.

## Approach

**1. The guard is scoped to the builds that have an include order** (`src/ui/sidebar.c`):

```c
#if !defined(HOST_TEST) && !defined(DEV_PERFILE_TU)
```

`DEV_PERFILE_TU` is set by `DEV_CFLAGS`, which both per-file targets compile through. Host
tests were already exempt for the same reason (#1520). This is not the weaker option, and the
claim is checkable rather than asserted: compiling `sidebar.c` standalone
(`psp-gcc <dev flags> -DUI_UI_C_INCLUDED=1 -c`) and reading `psp-nm -u` on the object lists
only header-declared symbols — `ui_set_id`, `ui_find_by_id`, `ui_label`, `ui_vbox`,
`ui_strpool_fmt`, `graphics_*`, `g_game_state` — and none of `ui.c`'s file-statics
(`g_ui_id_hash`, `ui_id_hash_func`, `ui_draw_leaf`, `layout_hbox`, …). In the per-file build
the compiler enforces the *stricter* form of the same invariant: an unpublished helper is an
implicit declaration plus a link error there, not something an include order can hide. The
unity build is the only build where the ordering is real, and there the guard still fires.

Rejected alternatives: (a) satisfy the marker for `sidebar.o` with a target-specific
`DEV_CFLAGS += -DUI_UI_C_INCLUDED` — the smallest diff, but it states an include that never
happened and would need a new Makefile line per guarded file; (b) drop the guard and check
`main.c`'s include order textually — that moves a compiler-enforced fact into a script, which
is what #1520 was written about.

**2. One gate, two callers.** New `Makefile` target `check-dev-build`, which *is*
`make profile`: the superset of the two per-file targets (same per-file objects and the same
dev link rule over the stripped `main.c`, plus the `-pg` objects, the `prof_shim` flush and the
EBOOT pack). Wired into `scripts/pre-merge-check.sh` as step 1d (right after the clean release
build, whose objects it reuses) and into CI's `psp-build` job, so the path cannot rot unnoticed
again. `docs/project/WORKFLOWS.md` now lists the profile target and the gate.

## Tasks

- [x] Scope the unity-order guard to the builds that can satisfy it (`DEV_PERFILE_TU`)
- [x] Set `-DDEV_PERFILE_TU` in `DEV_CFLAGS` (covers `dev` and `profile`)
- [x] `make check-dev-build`
- [x] `scripts/pre-merge-check.sh` step 1d
- [x] CI `psp-build` step
- [x] `docs/project/WORKFLOWS.md` Build section
- [x] Verification (below)

## Verification

- **Repro, before:** `make -j8 profile` → exit 2, `build/profile/src/ui/sidebar.o`,
  the guard's `#error` (line 16).
- **Gate, after:** `make check-dev-build` → exit 0 in 38 s.
  `build/profile/pspalatro_dev.elf`: 13,900,144 B, "ELF 32-bit LSB executable, MIPS …
  with debug_info, not stripped"; the compile line carries `-O0 -g -DDEV_PERFILE_TU -pg`
  and the link carries `-pg`.
- **End to end (the harness itself), the acceptance the card asked for:**
  `make profile-deploy` → headless PPSSPP v1.20.4 → `gmon.out` (1,777,400 B) in
  `~/.config/ppsspp/PSP/GAME/PSPalatro-t_6fead81f/` → `psp-gprof build/profile/pspalatro_dev.elf <gmon.out>`
  prints a flat profile: 35 functions, `dbg_putc` 34.26 %, `hal_display_wait_vblank`
  18.72 %, `stbi__paeth` 7.30 %, `dither_channel` 4.58 %. 358 `frame_end` lines in the same
  run's `debug.log`. (The `dbg_putc` bucket is the idle-time attribution artifact the
  profiling skill documents, i.e. the profile is the real instrument, not a new result.)
- **The gate has teeth (red side):** with `-DDEV_PERFILE_TU` removed from `DEV_CFLAGS` —
  the pre-fix state, no other change — `make check-dev-build` → exit 2,
  `src/ui/sidebar.c:24: error: #error "ui/sidebar.c must be included after ui/ui.c …"`,
  `make[1]: *** [profile] Error 2`, `make: *** [check-dev-build] Error 2`. Restored, the
  gate is green again.
- **Release unity unaffected:** `make -j8 EBOOT.PBP` → exit 0 (the guard still fires there;
  the unity TU compiles `ui/ui.c` before `ui/sidebar.c` as before).
- **`make test`** → "All suites passed", exit 0.

## Context sync

- [x] `docs/project/WORKFLOWS.md` — Build section: `make profile`, `make profile-deploy`,
  `make check-dev-build` (the psp-gprof harness was documented nowhere there before).
- [ ] `docs/project/CONTEXT.md` — no key file or constraint changed
- [ ] `docs/project/REFERENCES.md` — no skill or document added/removed
- [ ] `docs/ARCHITECTURE.md` — no layer change
- [ ] `bash scripts/check-context.sh` — **fails, pre-existing and unrelated**: it reports
  `docs/ORIENTATION-v1.6.md` (lines 111 and 174) still naming the retired `src/generated/`.
  That file is untouched by this branch (last modified by `921498e2`), so pre-merge-check
  step 0b is already red on this base for a reason that belongs to the doc-drift cards
  (#1561/#1563), not to this one.

## Notes

- The harness itself is untouched: `prof_shim.c`, `PROFILE_SECONDS`, the `build/profile/`
  layout and the `-pg` flags are as #954 left them. Only the compile was broken.
- The guard's `#error` text still says the node helpers "come from there". That is the
  historical claim #1520 wrote; the file actually calls only public API (evidence above), and
  the message is quoted in issue reports, so it was left as the card's repro fingerprint
  rather than reworded.
- `DEV_PERFILE_TU` is a build-mode macro, not a source-level fact: a future unity-order guard
  on another file inherits the exemption by using the same `#if !defined(HOST_TEST) &&
  !defined(DEV_PERFILE_TU)` idiom, and the per-file compile of that file is what will then
  prove the dependency is published.
- Not fixed here, because it is not this card: the issue-lease claim ref could not be created
  from this host for a **first** claim — the lease commits are parentless, and pushing one to
  GitHub fails (`RPC failed; HTTP 400`, reproduced with a bare `git push` of an orphan commit
  while a normal push from the same tree succeeds). Recorded on #1589 rather than worked
  around silently.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
