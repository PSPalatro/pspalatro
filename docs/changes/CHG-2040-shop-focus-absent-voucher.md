# CHG-2040-shop-focus-absent-voucher

type: fix
status: done
area: input
tags: [bug, input, shop, focus]
---

# CHG-2040-shop-focus-absent-voucher

<!-- Scaffolded by scripts/workflow/chg-new.sh; the id is the issue this branch
     serves, never typed by hand and never taken from INDEX.md. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |
| Issue | #2040 |

## Context

Follow-up to #1930 ("read the four files, the gaps may be measurement artifacts"),
applied to `src/screen/shop.c` — the highest-traffic screen in the game at 15.7%.

This turned out to be a **defect**, not a coverage gap, which is the higher-value
outcome. The rule: every transition in `src/input/input_shop.c` that moves focus
INTO a shop zone owning a row is guarded by that row's availability flag. Inside
`game_input_update_shop_boosters()` the guard appears **once and is missing twice,
twelve lines apart**:

| site | direction | target | guard |
|---|---|---|---|
| `input_shop.c:121` singles | RIGHT | SHOP_VOUCHER | `if (voucher_available)` |
| `input_shop.c:187` boosters | DOWN | SHOP_VOUCHER | `if (voucher_available)` |
| `input_shop.c:216` boosters | LEFT | SHOP_VOUCHER | **none** |
| `input_shop.c:219` boosters | LEFT | SHOP_VOUCHER | **none** |

Pressing LEFT in the booster row focuses `INPUT_FOCUSED_ZONE_SHOP_VOUCHER`
whether or not a voucher exists.

The draw side is correctly guarded, which is what makes the mismatch visible
rather than cosmetic:

- `shop.c:483` offers the voucher a focus frame only when `_voucher_visible`
  (`voucher_available`, or the redeem animation still live)
- `shop.c:835` draws the buy button and hint only under the same condition

So with no voucher on offer, focus names a zone that owns no card: nothing
highlights, no buy prompt, and every d-pad press leaves the shop. The player is
parked on a phantom zone with nothing on screen to explain it.

**Reachable in ordinary play.** `game_shop_buy_voucher()` (`game_shop.c:898`)
clears `voucher_available` as soon as the voucher is bought, and boosters
routinely remain unbought after that — the normal "bought the voucher, two
boosters still to sell" state. It also starts `false` when both the base and Plus
versions are already owned (`game_shop.c:618`).

Why no test caught it: `test_input_matrix.c`'s `test_shop_dpad_repeat_nav` drives
this handler but **never sets `voucher_available`**, so it reached the voucher
zone only by accident of default state, and asserted nothing about the absent case.

## Approach

Give LEFT the same guard its DOWN sibling already has, and apply it to **both**
LEFT paths — the sold-out branch (216) and the leftmost-booster `else` (219) —
because both lacked the check.

The fallback is `INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND`, which is where the other two
guarded transitions go when their target is unavailable. No new zone, no new flag,
no behaviour change on the path that already worked: with a voucher on offer, LEFT
still reaches the voucher zone (asserted, so the fix cannot silently break it).

Tests assert the **focus-zone invariant** — "focus must not name a row the shop is
not offering" — and pin all three sibling guards, not just the two that were wrong,
so the next divergence has somewhere to fail.

## Tasks

- [x] Read `shop.c`, `blinds.c`, `booster.c` and `input_shop.c` for the three
      named defect shapes
- [x] Identify the same-rule-differently-applied focus-zone divergence
- [x] Confirm reachability in ordinary play (not a synthetic state)
- [x] Fail-first test against shipped `main`
- [x] Fix both unguarded LEFT paths
- [x] Pin the two already-guarded siblings so they cannot regress silently
- [x] Prove it bites: 5 mutations, all caught

## Verification

Fails on shipped `main` (`2269d08e`) with:

```
FAIL: LEFT from the booster row with NO voucher on offer focused SHOP_VOUCHER —
that zone owns no card, so nothing highlights and there is no way back out.
Expected Next Round.
```

5 mutations of `game_input_update_shop_boosters()`, each reverted:

| # | mutation | result |
|---|---|---|
| S0 | revert the fix entirely (restore the shipped defect) | caught (134) |
| S1 | invert the guard | caught (134) |
| S2 | unguard only the leftmost-booster `else` | caught (134) |
| S3 | remove the guard from the DOWN sibling | caught (134) |
| S4 | remove the guard from the singles RIGHT sibling | caught (134) |

S3 and S4 matter as much as S0: they are the two sites that were *correct*, and
the suite now fails if they stop being correct. A test that only pins the broken
path lets the working ones rot silently.

- [x] `make -C tests/unit test_input_matrix && ./test_input_matrix` — 6 new cases pass
- [x] Same suite against unfixed `main` — fails, naming the phantom zone
- [x] 5/5 mutations caught
- [x] `make test` — all suites passed
- [x] `make pre-merge-check` — green

## Context sync

- [x] No — behaviour change is local to one handler; no context update needed

## Notes

Two things found and deliberately **not** changed, because each is a judgement the
shop's design should make rather than a defect I can prove:

1. **`ui_update_shop` traverses with an unbounded fixed stack.**
   `shop.c:1403` declares `struct UINode *stack[64]` and pushes without the
   `if (sp < 64)` bound that `ui_clear_all_focus` (`ui.c:1524`) applies to the
   identical traversal. Of nine such stacks in `src/`, only three bound-check the
   push. **Latent, not live**: the real shop tree is 42 nodes
   (`test_shop_builder` prints the count), so the stack cannot currently exceed 64.
   Recorded rather than fixed because it is a latent memory-safety hazard, not a
   wrong screen, and the bound belongs wherever the stack size is decided.

2. **`booster_count` has no `MAX_BOOSTERS` guard.** `shop.c:278` loops
   `for (b = 0; b < booster_count; b++)` over `boosters[MAX_BOOSTERS]` (30), and
   `game_shop.c:581` assigns it from `total_boosters` with no clamp. **Also safe
   today**, for a different reason: `total_boosters` comes from
   `g_settings.shop_booster_slots`, which `game_settings_load.c:83` clamps to
   `[1,4]` on load and `:312` re-validates. The unchecked path is the settings
   *write*, not the load.

The generalisable shape is worth keeping: **a guard that is correct at three call
sites and missing at the fourth is not caught by testing the three.** The existing
suite exercised this handler on five transitions and passed the whole time. What
found it was reading the three siblings side by side and noticing that two of them
checked a flag the third did not.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
