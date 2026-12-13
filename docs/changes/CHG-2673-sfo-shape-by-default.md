---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2673-sfo-shape-by-default

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-04 |
| Last updated | 2026-12-04 |
| Owner | build agent |

## Context

`make` produced a `PARAM.SFO` the console refuses, so every launchable build on 2026-12-03 had to be
assembled by hand. Two defects, both in the build:

1. `SFOFLAGS += -s DISC_ID=… -s DISC_VERSION=…` makes `mksfoex` write those keys **first**, which
   reorders the key table and changes the SFO's size. The console refuses any layout but mksfoex's
   default, and PPSSPP does not check, so months of emulator testing never saw it (#2670).
2. A command-line `SFOFLAGS=` replaces `build.mak`'s `:= -d MEMSIZE=… $(SFOFLAGS)`, silently dropping
   the 64 MB partition request. Several probe builds ran in the 32 MB partition, which produced the
   "the hardware only has 32 MB" conclusion and sent a whole session after a memory bug that the
   build had created (#2658).

## Approach

- **No `-s` for values.** `DISC_ID` and `DISC_VERSION` are patched **in place** after `mksfoex` writes
  its default layout (`scripts/sfo_set_inplace.py`). Size, key order, offsets and padding stay
  byte-identical to the accepted file; only the value bytes change. The script refuses a missing key
  (adding one would reorder the table) and refuses a value too long for its slot.
- **An id that fits.** The accepted SFO gives `DISC_ID` a 10-byte slot, and the old
  `PSPALATRO-<slug>` ids are 20–26 bytes. The branch is hashed into `PSPA` + five digits instead
  (`cksum(branch) % 100000`), which keeps per-worktree save isolation (#1302, #2203) and fits over
  mksfoex's default `UCJS10041` — same 9 characters. Measured over 203 live branches: 0 collisions.
  This is the one part of #2657 worth keeping; it is justified by the slot, not by the old claim that
  a custom id caused the refusal.
- **The guard.** The build fails when `$(SFOFLAGS)` has no `-d MEMSIZE=`, naming #2658 and the
  override channels that preserve it (`DISC_ID=`, `DISC_VERSION=`, `PSP_EBOOT_TITLE=`).

Trade-off: the SFO is now written twice (mksfoex, then patched). A single `-s` call would be simpler
and is exactly what the hardware refuses.

## Tasks

- Add `scripts/sfo_set_inplace.py`; patch `DISC_ID`/`DISC_VERSION` after mksfoex.
- Replace the `-s` appends; take over the SFO recipe so the patch runs where mksfoex does.
- Hash the branch id into `PSPA` + five digits; mirror it in the isolation guard and parity script.
- Fail the build when `SFOFLAGS` lacks `-d MEMSIZE=`.

## Verification

- [x] `make EBOOT.PBP` emits the accepted key order (`MEMSIZE, BOOTABLE, CATEGORY, DISC_ID, …`)
- [x] `DISC_ID=PSPA26551` patched into the 10-byte slot, `DISC_VERSION=1.00`, `MEMSIZE=2`
- [x] In-place patch leaves the SFO's size and order unchanged (printed by the script)
- [x] `SFOFLAGS="-s DISC_ID=X"` now fails with the #2658 message instead of building a 32 MB PBP
- [x] `scripts/check-disc-id-isolation.sh` passes, and now asserts the inverted invariant: no
      `-s DISC_ID=` in `SFOFLAGS`, an in-place patch step in the SFO rule, and the `MEMSIZE` guard
- [x] `scripts/check_disc_slug_parity.sh`: 242 branches, 0 mismatches

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
