---
type: doc
status: done
area: project
tags: [collection, mapping, parity]
---

# CHG-2976-collection-mapping

Issue: https://github.com/scotthawes/PSP-latro/issues/2976

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

Play-testing after #2960/#2964 reported that the collection showed different
cards than expected and wrong locked assets by card type. The grid indexed its
cells by C enum order instead of the reference `P_CENTER_POOLS` `order`, so
planets, vouchers, boosters, decks and (most visibly) blinds mapped to the
wrong item/icon. Locked and undiscovered cells were also conflated: every
unknown was a generic `?` or a real tile with a `?` glyph, instead of the
reference's separate `*_locked`, `*_undiscovered`, `tag_undiscovered` and
`b_undiscovered` cells; enhancements/seals were hidden although the reference
always shows them, editions omitted Base, and boosters collapsed 32 reference
variants to 15 cells.

## Approach

- Add explicit reference-order mapping in `src/game_util.c` for planet,
  voucher, deck (unlocked-first sort), booster (32 art variants) and blind
  cells, plus locked-state and discovery-slot lookups. Route art, popup text,
  discovery checks and the input detail guard through the same cell mapping.
- Store booster variant discovery as one bit per valid variant in the existing
  `discovered_boosters` bytes (old `0/1` values remain valid); buying a pack
  records its exact `image` variant and `game_discovery_count(9)` now counts
  the 32 reference variant bits.
- Draw reference placeholders: locked jokers `j_locked {8,9}`, locked vouchers
  `v_locked {8,3}`, per-set `*_undiscovered` cells with shared `?` only where
  `card.lua:4432-4439` overdraws it, `booster_undiscovered {0,5}` without a
  shared `?`, `tag_undiscovered {3,4}`, locked deck back `(285,1)`, and
  `b_undiscovered {0,30}` for blinds. Always show enhancements/seals; include
  edition Base as cell 0.
- Add host regressions in `test_collection_unlock` (complete order/discovery
  mapping) and `test_collection_runinfo_focus` (node art/UVs for locked and
  undiscovered cells and mapped order). Update the collection specs, plan and
  feature-parity notes.

## Verification

- [x] Host regressions:
  `test_collection_unlock` and `test_collection_runinfo_focus` pass.
- [x] `make edit-gate` against `origin/main`: 59 diff-linked suites, build ok,
  verdict ok (19s / 600s).
- [x] PSP build: `make -j8 EBOOT.PBP PSP_BASE=psCARD/PSPalatroD1 DISC_ID=PSPA66366`
  rc=0 (device smoke/deploy pending card plug-in).
- [x] Docs checks: `python3 scripts/check-doc-index.py`,
  `python3 scripts/check-docs-portable.py`, `python3 scripts/doc-status.py --check`,
  `bash scripts/check-context.sh`, `bash scripts/check-chg-record.sh`.
- [x] Goldens skipped per session direction.

## Context sync

- [x] No — collection UI/data mapping only; no architecture/ownership change.
  `bash scripts/check-context.sh` passed.

## Notes

- Booster bitmask uses the existing `discovered_boosters[15]` bytes without a
  profile size change; previous `1` flags behave as the first reference art
  variant discovered.
- Collection cell count now matches the spec: Editions 5 (including Base) and
  Boosters 32 reference variants.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
