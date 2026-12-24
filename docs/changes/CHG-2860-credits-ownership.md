---
type: doc
status: in-progress
area: project
tags: [credits,attribution,license]
---

# CHG-2860-credits-ownership

Issue: https://github.com/scotthawes/PSP-latro/issues/2860

## What changed

The project named nobody. Every attribution surface said "the PSPalatro team"
or "The PSPalatro authors", so neither the port's owner nor the people who
founded it were identified.

- **Credits screen** (`src/screen/credits.c`) names the owner — *PSP port (c) 2026
  Shawes* — and credits the original port — *Original PSP port by
  InternalRegister and Wheeler, 2025*. The fan-project disclaimer and the
  LocalThunk/Playstack lines are unchanged.
- **README** gained an "Authors and credits" section, and the License paragraph
  names Shawes as the holder.
- **NOTICE** names the holder and records the lineage: InternalRegister's first
  commit (2025-09-27), Wheeler's autumn-2025 work, and the current C tree as a
  rewrite rather than a relicensing of either.
- **PROVENANCE.md**, section "The port itself", records the same lineage with the
  commits that show it, so the authorship claim stays checkable.

## Why not the EBOOT

`scripts/deploy-card.sh` requires PARAM.SFO to carry exactly mksfoex's nine keys
in order, because the console refuses any other shape (#2670). There is no
`DEVELOPER` field to fill, so ownership cannot be labelled at the platform layer
without changing an SFO the card has been verified to accept.

## Goldens

The credits screen is one of the committed frames (`credits`), so its golden now
shows text that no longer exists — the same debt #2851 recorded for the three
collection frames, and not re-recorded for the same reason.

## Tests

`make edit-gate`: build plus the suites this diff links. No suite asserts the
credits strings, so the labels are held by review rather than by a test.
