---
type: doc
status: done
area: project
tags: [boss,hand,rule,parity]
---

# Boss hand-rule parity — `game_util_can_play_hand()` vs the reference

**Current** — game_util_can_play_hand() checked against the reference's rule.
| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |
| Origin | #1539's open question: does the predicate cover exactly the bosses the reference's `debuff_hand` does? |
| Issue | #1545 — filed from this audit (findings 1 and 2) |

## Why this exists

#1539 rebuilds the pre-play warning on `game_util_can_play_hand()` so the warning and the
refusal cannot drift apart. That makes the predicate the single statement of "this hand is
not playable", and makes its rule set worth auditing: a wrong rule is now *shown to the
player* rather than silently enforced. This document answers that audit.

## The reference's model

One function, `Blind:debuff_hand(cards, hand, handname, check)` (`blind.lua:519`), called from
two places:

- `cardarea.lua:168` — while highlighting, with `check = true`;
- `functions/state_events.lua:614` — at play time, with `check` nil. A truthy return does not
  block the play: `evaluate_play` takes its `else` branch, sets the hand's score to 0
  ("Not Allowed!"), consumes the hand, and evaluates Joker `debuffed_hand` (so Matador pays
  $8). See the #2933 correction below.

`check` is what keeps the highlight pass inert: The Eye and The Mouth record state
(`self.hands[handname]`, `self.only_hand`) **only** when `check` is falsy, so hovering a hand
cannot consume a boss's memory. The rejections come from three places:

- **Data on the boss** — `self.debuff.hand` (a forbidden hand type), `debuff.h_size_ge`
  (reject when fewer than N cards are played), `debuff.h_size_le` (reject when more than N).
  In the base data exactly one boss carries a rejection rule: The Psychic, `h_size_ge = 5`
  (`game.lua:285`). Nothing uses `h_size_le`; The Serpent's table is `debuff = {}`.
- **Name-keyed stateful specials** — The Eye (no repeated hand type), The Mouth (no hand type
  different from the first).
- **`self.disabled`** — `if self.disabled then return end` at the top: a blind whose ability is
  disabled rejects nothing at all.

The Arm and The Ox set `self.triggered` inside the same function but **never `return true`** —
they trigger effects, they do not reject a hand.

## The port's model

`game_util_can_play_hand()` (`src/util_boss.c:351-401`) hardcodes six branches:

| # | Boss | Condition | Basis in the port's own documents |
|---|------|-----------|-----------------------------------|
| 1 | The Psychic | `selected_cards_count != 5` | matches its description, "Must play 5 cards" (`util_boss.c:54`) |
| 2 | The Eye | `boss_eyes_used[hand]` | matches "No repeat hand types this round" |
| 3 | The Mouth | `boss_mouth_hand >= 0 && hand != boss_mouth_hand` | matches its description |
| 4 | The Serpent | `selected_cards_count < hand.card_count` | **contradicted** — see finding 1 |
| 5 | Cerulean Bell | the play must contain the forced card | **no basis** — see finding 4 |
| 6 | The Gauntlet | 1 hand only, exactly 4 cards | matches its description (`util_boss.c:106` area) |

It has **no** `disabled` check — see finding 2. The House's suit-uniqueness was removed
deliberately and *said so* (`// ponytail: removed THE_HOUSE suit-uniqueness restriction —
replaced with face-down-on-first-hand effect`): a named divergence, which is the pattern the
findings below are missing.

## Findings

### 1. The Serpent refuses partial hands, and nothing in the port supports that — **solid**

The port refuses a play against The Serpent unless *every* card in hand is selected. Its own
documents say The Serpent has no hand-shape rule at all:

- `docs/design/specs/boss-blinds.md:92` — "After Play or Discard, always draw 3 cards (ignores
  hand size)";
- `src/util_boss.c:67` — the same, as the boss's in-game description;
- `src/game_util.c:383` — the draw effect itself, `MIN(3, deck)` for The Serpent, ignoring hand
  size.

Nothing grants it a play restriction, and the extracted reference copy has `debuff = {}` for
it. Effect: holding eight cards, you cannot play a pair. This claim does not depend on the
reference's version — it is contradicted by the port's own spec, description and draw path.

### 2. Chicot does not exempt the predicate — **solid**

The port implements Chicot ("Disables the Boss Blind ability", `game_data.c:247`) as a
score-time skip (`events_score.c:239`, `:1521`; `game.c:94`). The reference instead disables the
blind itself, and `debuff_hand` returns early for a disabled one, so a Chicot holder can play a
hand the boss would otherwise reject.

In the port, a Chicot holder playing three cards into The Psychic is refused. The Psychic's
"must play 5 cards" *is* the blind's ability, so the card's own text is not honoured. This is a
port-internal contradiction: it does not depend on the reference's version.

### 3. The Psychic requires *exactly* 5, the reference requires *at least* 5 — **confirmed, fixed**

`h_size_ge = 5` rejects `#cards < 5`, so 6- and 7-card hands are legal against it; the port
rejected anything `!= 5`. It bites once hand size exceeds 5. It is not a port-internal
contradiction — the port's own description says "Must play 5 cards" — which is exactly why it was
marked confirm-first rather than reported as a bug. Confirming it (see *Evidence*, below) showed
the port's own reference tree carries `h_size_ge = 5`. Fixed in #1545.

### 4. Cerulean Bell refuses a play without the forced card — **kept, and now named**

The reference's Cerulean Bell acts in `Blind:drawn_to_hand()` — it force-highlights a card
without ever rejecting a hand — so playing without it is legal there. The port refuses, which
makes the showdown boss's punch legible in a port where the forced highlight is the whole visible
effect. That is a defensible reading, but it was undocumented, and an undocumented divergence is
indistinguishable from the two bugs above — which is the finding. Confirmed against the reference
tree and now named in a comment beside the branch (#1545), so it reads as a decision.

### 5. Structural: the rules are data in the reference and code in the port

The reference's rejections are mostly driven by `debuff.hand` / `h_size_ge` / `h_size_le` on
the boss table, so a rule travels with the boss that owns it. The port's are hardcoded
branches in one function keyed by boss id. The two cannot be kept in sync by construction, and
this audit is the manual substitute for that. Any future boss work should prefer adding the
rule beside its data, or say why not.

## Evidence, and the one question this audit originally could not close

- **The version question is settled: the two trees are identical.** The copy audited here was
  unzipped from the deployed `Balatro.exe` (54,536,299 bytes); the tree the port's specs cite,
  `Balatro V0.11/game_unpacked/`, is a gitignored artifact of `scripts/unpack_all_love.sh`
  (`.gitignore:85`), so it was produced the same way in a lane and compared:

  ```
  diff -q blind.lua game.lua        → identical
  diff -rq <local>/tmp/balatro-love <unpacked tree>   → no differences
  ```

  So the audit's two confirm-first findings are divergences against the port's own reference,
  not a version artefact. Fixed and named respectively in #1545.
- **What looked like a version difference was the port's own roster.** The port's showdown bosses
  ("Ultra Wall", "The Abyss", "The Gauntlet") appear **zero times** in either tree, while the
  reference's own ("Amber Acorn", "Verdant Leaf", "Black Hole") are present in both. The earlier
  reading of that — "maybe a different version" — had the evidence right and the conclusion
  wrong: the absent names are bosses the port added, and their rules (e.g. The Gauntlet's) are
  port rules with no counterpart to diverge from.
- What was **not** checked: card-level debuffs (`debuff_card`, the suit/face bosses), The Arm,
  The Ox, The Hook, The Tooth, The Water, The Wheel, The House, The Pillar, The Manacle, The
  Needle, The Fish, Verdant Leaf and the rest of the showdown set — i.e. every boss whose
  effect is not a *hand rejection*. A full roster pass is a separate job.
- The `check` flag has no counterpart in the port: the port's predicate is read-only, so there
  is nothing for The Eye and The Mouth to mutate during a highlight pass, and the stateful pair
  consequently behave correctly by construction.
- The "exactly one boss carries a rejection rule" claim is a **full scan**, not a sample: every
  `debuff = {…}` table in the copy resolves to 24 empty, four `suit`, one `is_face` and one
  `h_size_ge = 5` — there is no `hand =` rule and no `h_size_le` anywhere. The first pass used a
  pattern that required exact spacing (`debuff = {hand`), which would have missed
  `{ hand = … }`; the count above is the version that cannot.

## Correction (#2933)

The port's refusal model is a deliberate deviation, not the reference's behaviour: the
reference allows the play and scores the hand 0, while the port refuses before the play
(with the pre-play warning) and therefore does not consume the hand or trigger Matador for a
rejected hand. The data rules (Psychic `h_size_ge = 5`, Eye/Mouth state, disabled exemption)
still match the reference. The deviation is registered in
[`docs/feature-parity.md`](../../feature-parity.md#deliberate-deviations), and the state/timing
fixes are pinned by `test_boss_effects.c` and `test_events_score.c` (#2933).

## Outcome

- Findings 1, 2 and 3 fixed in #1545: The Serpent's branch removed, the disabled-boss exemption
  added, The Psychic's comparison corrected to `< 5`.
- Finding 4 kept and named in a comment beside its branch.
- The structural point stands: the reference carries these rules as boss data and the port as
  hardcoded branches, so a future boss's rule belongs beside its data, or with a stated reason.
- Because the predicate is what the pre-play warning reads (#1539), all four of these were
  visible to a player as wrong text as well as wrong refusals; one fix corrects both.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
