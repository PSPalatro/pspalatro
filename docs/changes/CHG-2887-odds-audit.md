---
type: doc
status: in-progress
area: project
tags: [shop,odds,parity]
---

# CHG-2887-odds-audit

Issue: https://github.com/scotthawes/PSP-latro/issues/2887
Audit: `docs/audit/SHOP-ODDS-2026-12-12.md`

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

The owner reported that the shop "always" offers jumbo Spectral packs and legendary
jokers, and asked for the probabilities to be checked against the source rather than
felt. The port's weights were scattered: single-item rates in `game_shop.c`, booster
weights in `game_data.c`, edition rates in `util_shop.c`, and no document put any of
them beside the reference's own tables.

## Approach

Read both sides and express each weighted choice as a share of the same denominator,
so a divergence is a number in a table. No behaviour changed in this branch — every
disagreement that needed one became its own ticket.

- **Singles**: port computes planet weight as the remainder of 100, so a base deck
  offers planets at 19.0 % where the reference has 14.3 % (`joker 20 / tarot 4 /
  planet 4` of 28).
- **Packs**: the port's Spectral row is exactly twice the reference's
  (`{1.2, 0.6, 0.15}` against `{0.6, 0.3, 0.07}`), which is the jumbo-Spectral half of
  the report. Every other kind matches to the weight.
- **Contents and picks match**, including the Mega pack's two picks and the first-shop
  Buffoon rule.
- **Editions** are 2-4x the reference for jokers and 6x for Standard-pack cards;
  enhancement and seal rates in Standard packs diverge too. These were outside the
  asked list but are the "everything is shiny" half of the report, so they are recorded
  and ticketed.

## Tasks

- Added `docs/audit/SHOP-ODDS-2026-12-12.md` with the tables and the method's source
  references, indexed in `docs/audit/README.md`.
- Filed #2891 (spectral pack weights), #2892 (base-deck singles), #2893 (joker
  editions), #2894 (standard-pack editions), #2895 (standard-pack enhancement and seal
  gating).
- Confirmed what already matches so the tickets do not re-open settled ground: pack
  contents, pick counts, prices, first-shop Buffoon, Ghost Deck's single rates,
  Tarot/Planet Merchant multipliers, and the Soul pool (#2868).

## Verification

- [x] Build passes (`make clean && make`) — N/A, docs-only branch
- [x] Tests pass (`make test`) — N/A, docs-only branch
- [x] Visual verification (if UI change) — N/A

## Context sync

- [x] No — change is internal, no context update needed

## Notes

Numbers in the audit were generated from the weights rather than recalled, and each
row names where both sides' inputs come from — the port's file and line, the
reference's file and line — so a reader can check a figure without trusting the table.

`docs/audit/` is a dated-record corpus: the date in the filename is the status, and the
row in its README is what keeps it reachable.

## See Also

- [[docs/audit/SHOP-ODDS-2026-12-12|The audit]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
