---
type: doc
status: done
area: project
tags: [build, warnings]
---

# CHG-2703-warning-gate

| Field | Value |
|-------|-------|
| Created | 2026-12-08 |
| Last updated | 2026-12-08 |
| Owner | build agent |

## Context

`Makefile`'s CFLAGS passed `-w`, so every warning in the unity build was discarded. Two real
defects shipped that way: `blind_infos[3]` with six initialisers (#2695) and two `%X` format
mismatches (#2703). Actions is disabled (#2577), so no CI job looked either.

The same pass fixed #2699 (the debug-log timestamp divided by `res / 1000`).

## Approach

- **Substitutable warning flag.** `CFLAGS` now uses `$(WARNFLAGS)`, defaulting to `-w`. `-w` wins
  over a later `-Wall` (verified), so appending warnings at the call site cannot work; the flag
  itself has to be replaceable.
- **`scripts/check-warnings.sh`** rebuilds the unity object via
  `make WARNFLAGS="-Wall -Wextra" src/main.o` (deleting the object first so it actually compiles).
  It fails on a denylist of classes that are at zero: excess array initialisers, `-Wformat`
  mismatches, and discarded `const` qualifiers. The ~180 `-Wswitch`/`-Wunused-label` warnings are
  conventions and stay warnings — `-Werror` would make the gate ignored.
- **`make check-warnings`** target and a **step 1b-2** in `scripts/pre-merge-check.sh` (the release
  gate), next to cppcheck. A host without `psp-gcc` gets a loud skip, matching the cppcheck row.
- **#2699**: `tick * 1000 / hz` with `hz = res ? res : 1000`, so a resolution under 1000 Hz no
  longer divides by zero and a non-multiple resolution is not truncated twice.
- Fixed the two `%X` sites (`(unsigned)c->color`) and the two const writes (`joker_sustain.c`,
  `audio.c`).
- The new gate found one more real truncation on its first run: `ui_settings.c` formatted `%g`
  into `char buf[8]`. Widened to 16.

## Tasks

- Added `WARNFLAGS`, `scripts/check-warnings.sh`, the `check-warnings` target, and the release-gate
  step.
- Fixed the debug-log arithmetic, the format casts, the const writes, and the `%g` buffer.

## Verification

- [x] Build/warnings — `make check-warnings`: clean
- [x] The gate can fail — before the fixes it reported three `excess elements in array initializer`
      warnings and the `%g` truncation, exit 1; after, exit 0
- [x] Tests — `make edit-gate`: build ok, all mapped suites pass; exit 3 **coverage gap** for
      `src/debug_log.c` (host build excludes the RTC block under `HOST_TEST`) and
      `src/ui/ui_settings.c` (no suite links it). The warning gate itself is the compiled proof.
- [ ] `make landing-gate` — could-not-audit in this checkout: no bootable runtime

## Context sync

- [x] No — change is internal; `release-gate` is the existing entry point, so the documented
      three-tier command set is unchanged
- [ ] Yes — updated:

## Notes

Closes #2703 and #2699.

This branch also carries the one-character `blind_infos[3]` → `[6]` fix from #2695: the warning
gate cannot pass until that defect is gone, and #2706 owns the change. When #2706 merges first the
line is a no-op on rebase; the duplicate is deliberate, not a second fix.
