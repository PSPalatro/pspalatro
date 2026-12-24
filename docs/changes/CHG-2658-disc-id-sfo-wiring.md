---
type: doc
status: done
area: build
tags: [build, sfo, disc-id]
---

# CHG-2658-disc-id-sfo-wiring

Issue: https://github.com/scotthawes/PSP-latro/issues/2658

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

`SFOFLAGS` used to carry `-s DISC_ID=$(DISC_ID)`, so overriding `SFOFLAGS`
directly could change PARAM.SFO while leaving `-DDISC_ID` (and `SAVE_PATH`)
unchanged. `#2673` already moved both fields to an in-place post-mksfoex patch
and added the `-d MEMSIZE=` guard, so the default `SFOFLAGS` no longer carries
`-s DISC_ID=`. A command-line `SFOFLAGS=` can still reintroduce
`-s DISC_ID=`/`-s DISC_VERSION=`, which reorders the key table the console
refuses (`#2670`) and bypasses the in-place patch. The isolation guard did not
exercise the override channel or the rebuild inputs, and
`check_sfo_prerequisites.sh` still used an 18-byte proof DISC_ID that the
10-byte accepted slot rejects, so that guard failed on main.

The object-rebuild path is `.makeflags`: `STAMP_CFLAGS` is built from CFLAGS,
which already contains `-DDISC_ID`. Changing `DISC_ID` therefore changes the
stamp and recompiles `main.o`; a two-build check showed different EBOOT hashes
with matching PARAM.SFO and `main.o` DISC_ID strings. The issue's "does not
recompile" observation predates/comes through the SFOFLAGS split path.

## Approach

- Add parse-time Makefile errors when `SFOFLAGS` contains `-s DISC_ID=` or
  `-s DISC_VERSION=`, pointing callers at the `DISC_ID=` / `DISC_VERSION=`
  variables that reach both the SFO patch and the compile flags.
- Extend the `disc-id-wiring` test seam to print `SFO_WANTED` and
  `STAMP_CFLAGS`.
- Extend `scripts/check-disc-id-isolation.sh` to assert:
  - `DISC_ID=` reaches `-DDISC_ID`, `SFO_WANTED`, and `STAMP_CFLAGS` (the
    object-rebuild input), while keeping `SFOFLAGS` free of `-s DISC_ID=`;
  - `SFOFLAGS` carrying `-s DISC_ID=` or `-s DISC_VERSION=` is refused and
    names the variable override channel;
  - the existing `SAVE_PATH` derivation check accepts the current
    `SAVE_DIR`/`SAVE_PATH` split in `src/save.h`.
- Fix `scripts/check_sfo_prerequisites.sh` step 4 to use a PSP-shaped 9-character
  `PSPA21390` proof ID so the in-place 10-byte slot patch accepts it.

## Tasks

- Updated `Makefile` SFOFLAGS guards and `disc-id-wiring` seam.
- Updated `scripts/check-disc-id-isolation.sh` and
  `scripts/check_sfo_prerequisites.sh`.
- Added plan `docs/plans/2658-disc-id-sfo-wiring.md` and linked it from
  `docs/README.md`.

## Verification

- [x] `bash scripts/check-disc-id-isolation.sh` — all assertions pass
- [x] `bash scripts/check_sfo_prerequisites.sh` — all checks pass
- [x] Real `make EBOOT.PBP DISC_ID=PSPA44444` — EBOOT hash changes, `PARAM.SFO` and `src/main.o` both carry `PSPA44444`
- [x] `make EBOOT.PBP SFOFLAGS='-d MEMSIZE=2 -s DISC_ID=PSPA99999'` — refused, names `DISC_ID=`
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`

## Context sync

- [x] Yes — `Makefile` comment and golden/build docs remain the source for SFO
  override channels; no other context file needed changes.

## Notes

The MEMSIZE guard from `#2673` already covered the second half of the original
report. This change closes the remaining SFOFLAGS override hole and makes the
isolation/rebuild contract executable in the guard suite.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
