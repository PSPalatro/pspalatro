---
type: change
status: archived
area: project
tags: [chg, boss,rule,parity]
created: |
---

# CHG-1976-boss-rule-parity

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |
| Issue | #1976 |
| Origin | #1539 left the parity question open; this audit answers it |
| Related | #1537, #1482 |

> **Re-filed from #1545 (#1965).** This record was scaffolded as
> `CHG-1545-boss-rule-parity`, duplicating `CHG-1545-boss-rules`, so `INDEX.md`
> carried id 1545 twice.
>
> It is filed under **#1976** rather than #1539 because `check-chg-record.sh` rule 2
> is explicit: "a second landing of one issue needs its own issue: the id *is* the
> issue number, and a collision here is indistinguishable from the double-claim
> this rule exists to catch" (#1551). One issue holds one record, and
> `CHG-1539-boss-warning.md` already holds #1539.
>
> The audit is a distinct piece of work from the fix, not a duplicate of it: it
> compares the port's six hardcoded branches against the reference's data-driven
> `debuff_hand` and writes its own artifact. Its two Solid findings — The Serpent's
> hand-shape restriction, and Chicot not being exempt — are precisely the defects
> `CHG-1545-boss-rules` then repaired, which credits it by PR number: "The parity
> audit (`docs/design/specs/boss-hand-rule-parity.md`, #1546) found four ways
> `game_util_can_play_hand()` differs from the reference".
>
> #1545 keeps the fix. This keeps the audit that found it, so the audit/fix
> distinction survives instead of being merged into one record. Renamed with
> `git mv`, so the history follows the file.

## Context

#1539 rebuilt the pre-play warning on `game_util_can_play_hand()` so the warning and the
refusal could not drift apart, and deliberately left one question open rather than assume it:
does the predicate's rule set cover exactly the bosses the reference's `debuff_hand` does?

Answering it manually became cheap once the two mechanisms were side by side, and the answer is
no — with one finding that does not depend on reference-version questions at all.

## What changed

`docs/design/specs/boss-hand-rule-parity.md` — the audit: the reference's model (one
`debuff_hand`, data-driven by `debuff.hand` / `h_size_ge` / `h_size_le` plus name-keyed stateful
specials, with `check` keeping the highlight pass inert and `self.disabled` exempting a disabled
blind), the port's six hardcoded branches, and four findings ranked by what they rest on.

- **Solid:** The Serpent refuses partial hands although the port's spec, its boss description
  and its own draw path all describe a draw effect and no hand-shape rule; and Chicot does not
  exempt the predicate, so a holder is refused a play the card's own text says it switched off.
- **Version-dependent:** The Psychic's `!= 5` against the reference's `< 5` (`h_size_ge`), and
  Cerulean Bell's refusal of a play without the forced card.
- **Structural:** the reference carries these rules as boss data, the port as branches in one
  function, so they cannot stay in sync by construction.

## Verification

- The reference's rejection set was read from the engine (`blind.lua:519-567`) and its two call
  sites (`cardarea.lua:168` highlight with `check = true`, `functions/state_events.lua:614` play),
  not inferred from the port's comments.
- "Exactly one boss carries a rejection rule" is a **full scan** of every `debuff = {…}` table in
  the copy — 24 empty, four `suit`, one `is_face`, one `h_size_ge = 5`, no `hand =` and no
  `h_size_le`. An earlier pass used a pattern requiring exact spacing (`debuff = {hand`) and
  would have missed `{ hand = … }`; the scan is the form that cannot.
- The port's six branches were read from `src/util_boss.c:351-401` in full rather than from the
  audit's own summary.
- The Serpent and Chicot findings were checked against the port's documents (the boss spec at
  `docs/design/specs/boss-blinds.md:92`, the description at `src/util_boss.c:67`, the draw at
  `src/game_util.c:383`, Chicot's card text at `src/game_data.c:247`) so they stand without a
  reference-version claim. This document changes no code.

## Limits, stated in the document rather than only here

The extracted tree is **not** provably the tree the port was ported from: the port's showdown
bosses ("Ultra Wall", "The Abyss", "The Gauntlet") appear zero times in it while its own
("Amber Acorn", "Verdant Leaf", "Black Hole") are present, and the tree the port's specs cite
(`Balatro V0.11/game_unpacked/`) is a gitignored artifact of `scripts/unpack_all_love.sh` that
is absent from this checkout. Findings 3 and 4 are marked version-dependent for that reason.
Card-level debuffs and every boss whose effect is not a hand rejection were not checked.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
