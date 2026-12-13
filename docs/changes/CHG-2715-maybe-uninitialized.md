---
type: doc
status: done
area: project
tags: [build, warnings]
---

# CHG-2715-maybe-uninitialized

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

`scripts/check-warnings.sh` (#2708) enforces three warning classes at zero. `-Wmaybe-uninitialized`
was held back because the four sites it reported were real defects, all fixed and merged:

- #2709 — tarot/planet `from_zone` lost across the coroutine stage switch
- #2710 — collection edition icons read `_tex`/`_u`/`_v` uninitialised
- #2711 — shop `_t`/`_u`/`_v` outside the item-type switch

`main` now compiles clean at `-Wall -Wextra -O3`.

## Approach

Add `\[-Wmaybe-uninitialized` to the gate's enforced patterns. No flag change: the gate already
compiles the unity TU at the build's `-O3`, which is the level the warning appears at. The header
list and the clean-run summary name the new class.

## Tasks

- Added the pattern and updated the script's own documentation strings.

## Verification

- [x] `make check-warnings` clean on `main`
- [x] The gate can fail: reintroducing the #2710 regression (`int _tex; float _u, _v;` in
      `draw_ui.c`) produced three `maybe-uninitialized` warnings and exit 1; the probe was reverted
      and the clean run repeated
- [ ] `make landing-gate` — could-not-audit in this checkout: no bootable runtime

## Context sync

- [x] No — change is internal to the gate script
- [ ] Yes — updated:

## Notes

Closes #2715. The denylist stays deliberately narrow; the next class joins only after its count is
driven to zero.
