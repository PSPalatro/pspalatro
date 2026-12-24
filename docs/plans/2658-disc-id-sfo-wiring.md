---
type: doc
status: done
area: build
tags: [build, sfo, disc-id]
---

# Plan: #2658 — SFOFLAGS/DISC_ID wiring hardening

**Current** — implemented for #2658; once landed it is the record of the decision.
**Issue:** [#2658](https://github.com/scotthawes/PSP-latro/issues/2658)

## Problem

A command-line `SFOFLAGS=` override can carry `-s DISC_ID=` or
`-s DISC_VERSION=`. Even after `#2673` switched the build to in-place SFO
patching, those flags still reorder the key table the console refuses (`#2670`)
and bypass the patch. The original report also asked for the DISC_ID override
channel and rebuild inputs to be guarded, and for the SFO to match the compiled
`SAVEDATA` path.

## Fix

1. `Makefile`: reject `-s DISC_ID=` and `-s DISC_VERSION=` in `SFOFLAGS` at
   parse time, naming `DISC_ID=` / `DISC_VERSION=` as the override channel.
2. `Makefile`: expose `SFO_WANTED` and `STAMP_CFLAGS` on the `disc-id-wiring`
   test seam so the isolation guard can assert the override reaches the SFO
   rebuild input and object flag stamp.
3. `scripts/check-disc-id-isolation.sh`: exercise `DISC_ID=` overrides through
   CFLAGS, `SFO_WANTED` and `STAMP_CFLAGS`; assert `-s DISC_ID=` /
   `-s DISC_VERSION=` SFOFLAGS are refused; update the `SAVE_PATH` source check
   to the current `SAVE_DIR`/`SAVE_PATH` split.
4. `scripts/check_sfo_prerequisites.sh`: use a valid 9-character PSPA proof ID
   for the 10-byte SFO slot.

## Verification

- `bash scripts/check-disc-id-isolation.sh`
- `bash scripts/check_sfo_prerequisites.sh`
- two `make EBOOT.PBP DISC_ID=...` builds differ and carry the matching ID in
  `PARAM.SFO` and the built `src/main.o` object
- `edit-gate --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`

## Record

- Change record: `docs/changes/CHG-2658-disc-id-sfo-wiring.md`.
