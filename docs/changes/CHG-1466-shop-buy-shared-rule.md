---
type: change
status: archived
area: project
tags: [chg, shop,buy,shared,rule]
created: |
---

# CHG-1466-shop-buy-shared-rule

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

**P3 S2h of the #1333 stack** — the remaining four handlers of the per-function pass (#1455's
remainder): `buy_joker`, `buy_consumable`, `buy_voucher`, `sell_joker`. Each re-derived its
end-of-action focus by hand instead of calling `game_focus_after_action()` (#1451). `buy_joker`
also stored its origin in the event framework's `params[0]` (via `AUTO_EVENT_SET_VAL`), which
becomes a function-scoped local like tarot (#1458) and planet (#1460).

## Approach

Each handler's container-if-holding / else-default block becomes one call to the shared rule, and
buy_joker's capture becomes a local declared before `AUTO_EVENT_START()`.

**Every shape was asserted before anything was written**, and the transform refuses wholesale rather
than applying the shapes it recognises. That is the fix for the mistake in #1464: a script with
`set -u` but not `set -e` let a refused transform continue into a commit, producing a record with
no source change. This one runs under `set -euo pipefail` and refuses before writing.

## Second increment: the shop-after-action rule named

\`buy_consumable\`'s choice (405-413) and \`buy_joker\`'s singles branch (227-238) are **the same
decision**, and it is not the container/default rule — it is the shop's first *occupied* tile, with
its highlight, or the way onward when the shop is empty:

\`\`\`
if (g_game_state.shop.item_count > 0) {
    ...input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
    ...ui_anim.highlighted_item = game_util_get_first_shop_single_index();
} else {
    ...input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
}
\`\`\`

Named \`game_focus_shop_after_action()\` and called from both sites. The zone and the highlighted tile
move together — that is why it wants one name rather than two derivations.

**Left out deliberately:** \`buy_joker\`'s booster branch (the booster rail while a pack is unfinished,
a \`game_go_to_stage\` when it is not) is a different decision. And \`buy_voucher\` (664) focuses
\`SHOP_NEXT_ROUND\` unconditionally: under this rule a voucher purchase would focus the shop singles
instead, since buying a voucher does not empty the shop. That difference may be deliberate, so it is
annotated in place as an open question (#1466) rather than converted on a guess.

## Tasks

- [x] \`sell_joker\`'s end-of-action focus calls the shared rule
- [x] The shop-after-action rule named; \`buy_consumable\` and \`buy_joker\`'s singles branch onto it
- [ ] \`buy_voucher\`'s unconditional next-round focus confirmed or changed (open question)
- [ ] The sentinel retired; the range-test check
- [x] The other three measured and scoped out with their line references, not converted
- [ ] A shop-tile rule named, then those three onto it
- [ ] The sentinel retired; the range-test check

## Verification

| what | result |
|---|---|
| shapes asserted before the write | all matched, listed in the run |
| `make` (PSP unity build) | exit 0 |
| `make test` | exit 0, all suites passed |
| `git clang-format --diff` (22.1.8) | clean |

## Notes

- **"The remaining N handlers" was not one mechanical pass.** Of the eight handlers that touch the
  zone, the split is: two needed a local (tarot #1458, planet #1460), two matched the shared
  container/default rule (sell-consumable #1462, sell_joker here), and three follow a rule that has
  not been named yet. The transform refused the three rather than forcing them, which is how the
  distinction surfaced — a bulk conversion would have silently moved the cursor onto a different
  shop tile on the auto-play path, where no test in this repo looks.
- The refusal was structural, not incidental: every shape is asserted before anything is written, and
  the run writes only when all of them match. Under \`set -euo pipefail\`, a refusal stops the run
  rather than continuing into a commit (the #1464 mistake).

## Context sync

- [x] No — internal plumbing.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
