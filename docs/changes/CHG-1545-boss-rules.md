---
type: change
status: archived
area: project
tags: [chg, boss,rules]
created: |
---

# CHG-1545-boss-rules

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |
| Issue | #1545 |
| Origin | #1539's parity question, answered by the audit in #1546 |

## Context

The parity audit (`docs/design/specs/boss-hand-rule-parity.md`, #1546) found four ways
`game_util_can_play_hand()` (`src/util_boss.c`) differs from the reference, and left two of them
marked confirm-first because the reference tree it audited could not be *proven* to be the tree
the port was ported from. This change closes that question, fixes the three confirmed defects, and
names the fourth as a decision.

The predicate matters beyond the refusal: it is what the pre-play warning reads (#1539), so a
wrong rule was telling the player their hand would not score as well as refusing it. One fix
corrects both surfaces.

**The version question is settled.** The tree the port's specs cite — `Balatro V0.11/game_unpacked/`
— is a gitignored artifact of `scripts/unpack_all_love.sh` (`.gitignore:85`), so it was produced
from the deployed `Balatro.exe` (54,536,299 bytes) in this lane and compared against the copy the
audit used: `diff -q` on `blind.lua` and `game.lua` reports identical, and `diff -rq` over the whole
tree reports **no differences**. The port's own "showdown" names ("Ultra Wall", "The Abyss", "The
Gauntlet") are absent from both trees, while the reference's ("Amber Acorn", "Verdant Leaf", "Black
Hole") are present in both — so what looked like a version difference is the port's own added
roster, and its rules have no counterpart to diverge from.

## What changed

- **The Serpent's restriction is removed.** It refused any hand that was not the whole hand, so
  holding eight cards meant you could not play a pair. The reference gives it `debuff = {}`, and so
  does every document in this repo: `docs/design/specs/boss-blinds.md:92` ("always draw 3 cards,
  ignores hand size"), the boss's description at `src/util_boss.c:67`, and the draw itself in
  `game_util_get_draw_count()`. The comment left in its place records all three.
- **A disabled boss now imposes no restriction.** The reference returns early for one
  (`blind.lua:519`), and the port's only disabler is Chicot ("Disables the Boss Blind ability",
  `game_data.c:247`). The port already honours Chicot in two places — card debuffs
  (`src/util_boss.c:292`) and the score-time skip (`:406`) — which is what made the hand predicate
  the outlier rather than the rule: a holder was refused a play the card's own text says it
  switched off.
- **The Psychic's comparison is corrected** from `!= 5` to `< 5`. The reference's rule is
  `debuff.h_size_ge = 5` (`game.lua:285`), i.e. *at least* five, so six and up are legal; the port
  refused them. It only bites once hand size exceeds five.
- **Cerulean Bell is kept and named.** The reference force-highlights the card
  (`Blind:drawn_to_hand`, `blind.lua:567`) but never refuses a hand that omits it, so the port is
  stricter on purpose — it makes the showdown boss's punch legible where the forced highlight is
  the whole visible effect. It was undocumented, which is why the audit read it as a defect; the
  branch now carries a comment in the style of The House's removal, so it reads as a decision.
- `tests/unit/test_automated_events.c` — four cases (The Psychic's `<5`/`5`/`7`, The Serpent's
  partial hand, Chicot's exemption, Cerulean Bell's pinned divergence), each written to fail on the
  pre-change code.
- `docs/design/specs/boss-hand-rule-parity.md` — the version question moved from *Evidence limits*
  to a settlement with the commands and their results; findings 3 and 4 re-labelled; the closing
  section changed from "what to do" to what was done.

## Verification

- `test_automated_events`: the new section prints four PASS lines and the suite ends
  `All automated event tests passed` (`RUN_RC=0`, 22 PASS lines total).
- **The assertions have teeth, checked rather than assumed:** reverting `src/util_boss.c` to the
  committed pre-fix version (with the test binary and the stale `util_boss.o` removed, so the arm
  really rebuilt) makes the suite **abort with `rc=134`** at the first discriminating case.
  Restoring the fix and rebuilding cleanly gives `rc=0`. The earlier #1539 landing was misread once
  as a regression because a relink had not fired, which is why each arm here deletes the binary
  first.
- Full host suite and the pre-merge gate as recorded on the PR.

## Limits

- The audit checked hand *rejections* only. Card-level debuffs and the ~25 bosses whose effects are
  not hand restrictions were not compared, and the audit document says so; a full roster pass is a
  separate job.
- The structural finding stands unfixed by design: the reference carries these rules as boss data
  (`debuff.h_size_ge` etc.) and the port as hardcoded branches, so the next boss's rule belongs
  beside its data or with a stated reason. Converting the predicate to a data table is a bigger
  change than this defect warrants and would want its own issue if it is wanted at all.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
