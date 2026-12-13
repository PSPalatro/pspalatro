# CHG-1783-shop-voucher

| Field | Value |
|-------|-------|
| Created | 2026-09-22 |
| Last updated | 2026-09-22 |
| Owner | build agent |

## Context

#1783: no voucher appears in the shop — stocked, slotted, and buyable
in code, invisible in play and in the shop golden.

## Verdict

NOT_REPRODUCIBLE on current main. No code changed.

## Evidence

- Host probe (game→shop warp driven through the real deferred switch):
  `voucher_available=1`, `voucher_type=8` (Tarot Merchant), position set
  `(195, 215)`, items stocked. Stocking works.
- Device probe (same warp on hardware path, since reverted): `tile=49`
  (valid handle), `u=72 v=1` — art lookup works.
- Close-up of the voucher slot on a live tip capture: a complete voucher
  card — gold frame, art, name plate, `$4` price tag (Tarot Merchant
  costs $4). The same crop of the committed golden is byte-identical
  (md5 match, 0.0 mean diff). The card the issue says is missing is
  drawn, priced, and framed in both.
- Supporting checks, all green: all 32 voucher types map to valid atlas
  tiles; `Vouchers_0_0`/`_1_0` carrays built and registered; focus wiring
  reaches `INPUT_FOCUSED_ZONE_SHOP_VOUCHER`; builder rows disjoint, update
  never repositions.

## Notes

- Likely the report predates the visible state or misread the small card
  below the consumables; the golden it cites already contains the card.
- Probe files (`src/main.c` instrumentation, host stocking probe) were
  reverted/deleted after use — only this record ships.
