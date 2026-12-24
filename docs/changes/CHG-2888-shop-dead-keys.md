---
type: doc
status: in-progress
area: project
tags: [shop,input,navigation]
---

# CHG-2888-shop-dead-keys

Issue: https://github.com/scotthawes/PSP-latro/issues/2888

## The fault

Two shop directions did nothing at all in the shape the owner hit — a shop with no
packs:

- `input_shop.c`, singles **DOWN → boosters only if `booster_count > 0`**: with no
  packs, DOWN was swallowed.
- `input_shop.c`, boosters **DOWN → voucher only if `voucher_available`**: with no
  voucher, DOWN was swallowed.

With both absent the shop had directions that silently did nothing, which reads as
"cannot navigate" rather than "nothing there".

## The fix

Both now fall through one step down the column: singles → Next Round when there are
no packs, boosters → Next Round when there is no voucher. No transition focuses an
absent container, which is the invariant the existing guard was protecting, and it
still holds.

## Tests

`test_input_matrix` gains `test_shop_down_never_dead_ends`:

- singles DOWN with no packs lands on Next Round;
- boosters DOWN with no voucher lands on Next Round.

The existing `test_shop_never_focuses_an_absent_voucher` case (d) pinned the old
swallow as "DOWN refuses the voucher zone". It still asserts the refusal, and now
also asserts where focus *does* go, so the dead key cannot come back as a "pass".
