# CHG-1784-coupon-trigger-fires

| Field | Value |
|-------|-------|
| Created | 2026-09-22 |
| Last updated | 2026-09-22 |
| Owner | build agent |

## Context

Earned Coupon Tags never paid off: `TAG_TYPE_COUPON` was registered for `TAG_TRIGGER_SHOP_FINAL` (tag_data.c:33) and the arm sets `coupon_active` game_types.h:1000-194), but nothing in `src/` ever fired the trigger. The shop-entry init path fired every other shop trigger and omitted this one.

## Change

- `src/game_shop.c`: fire `tag_process_trigger(TAG_TRIGGER_SHOP_FINAL)` in the `init` path after voucher stocking (+ debug event, matching the file's convention).
- `tests/unit/test_tag_system.c`: Group 13 — queue a Coupon, fire `SHOP_FINAL`, assert `coupon_active` set.

## Verification

- `test_tag_system`: 77 PASS, 0 FAIL (incl. new Group 13).
- `test_game_shop`: all pass (buy arm with preset flag, test 13).
- Docs §9d table (tags.md) lists every other shop trigger; the omission is the tell.
