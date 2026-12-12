---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2308-joker-predicate-parity

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-18 |
| Last updated | 2026-10-18 |
| Owner | build agent |

## Context

`src/joker_predicates.c` dispatches the table-driven jokers. #2138 fixed four branches there
(Wild/Smeared suit, Stone bypass for `JP_CARD_FACE`/`JP_RANK_BITMASK`, zero-repeat retriggers,
Erosion's negative mult), but the audit behind it counted *wiring* — that a call site exists —
not whether a branch applies the same rule as the canonical classifier the hand-written joker
paths in `events_score.c` use. `tests/unit/test_joker_predicates.c` could not catch the rest:
it asserts against local structs and never calls `joker_eval_predicate()`.

Cross-checking every `case JP_*` branch against `game_util_is_card_suit` /
`game_util_is_card_face` / `game_util_is_card_rank` / `card_is_stone` / `card_is_steel` found the
same Stone-hole on the rank branches #2138 did not reach: `JP_CARD_RANK`, `JP_CARD_ACE`,
`JP_CARD_RANK_RANGE` and `JP_CARD_RANK_SET` read `card->rank` directly and skipped the
`card_is_stone()` exclusion `game_util_is_card_rank()` owns. A Stone card keeps its rank field
while `enhancement == STONE`, so a Stone Ace (Scholar), King, 4/10 (Walkie Talkie) or 2–5 (Hack)
paid where the reference pays nothing.

## Approach

Three parts, per the issue:

1. **Inventory** every `case JP_*` branch: does it call the canonical classifier, and is that the
   same one the hand-written path uses? Recorded in a scratch report; the four rank branches
   above are the only new divergences.
2. **Cross-check tests** at the `joker_eval_predicate()` seam — the real dispatcher against real
   `JokerEffect` / `Card` values and the shipped `g_joker_effects[]` rows, following
   `test_joker_parity_2138.c` rather than the local-struct style. New suite
   `tests/unit/test_joker_parity_2308.c`, wired into `tests/unit/Makefile` with its own
   `*_SRCS`/`*_TARGET` block and one build rule (the two suites share the events-children link
   set).
3. **Fix only the divergences the inventory found**: route `JP_CARD_RANK` / `JP_CARD_ACE`
   through `game_util_is_card_rank()` and lead `JP_CARD_RANK_RANGE` / `JP_CARD_RANK_SET` with
   `card_is_stone()` — the shape #2138 already used for `JP_RANK_BITMASK`. No other predicate
   behaviour changes.

Drive test-first: the Stone cases failed before the fix and pass after. `docs/feature-parity.md`
now says "wired" (dispatch row exists) where it used to imply "verified", and names the tests
that verify the predicate rules.

## Tasks

- Audit every `case JP_*` in `src/joker_predicates.c` against the canonical classifiers
- Add `tests/unit/test_joker_parity_2308.c`; wire its `*_SRCS`/`*_TARGET` block + rule into `tests/unit/Makefile`; regenerate `targets.mk`
- Fix the four rank branches to apply the `card_is_stone()` exclusion
- Split "wired" from "behaviourally verified" in `docs/feature-parity.md`, citing #2308 and the tests
- Change record `CHG-2308-joker-predicate-parity.md`

## Verification

- [x] New Stone-exclusion cases fail against the pre-fix predicates, then pass after the fix
- [x] Six single-branch mutations (raw rank, no Stone guard, `>= 5`→`> 5`, repeat arm off) each re-fail the suite
- [x] `make -C tests/unit run` green — 111 suites, 0 failures, no unwaived sanitizer findings
- [x] `make check-docs` green
- [x] `bash scripts/check-chg-record.sh` green
- [x] `git clang-format --diff --commit github/main -- src/ tests/` clean
- [ ] PSP build — needs PSPSDK; the change is host-verifiable C only (no PSP-specific code path)

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- Open, deliberately not fixed (recorded in `docs/feature-parity.md`): `JP_DECK_HAS_ENHANCED`
  pays at `count >= 5` where the reference Driver's License needs 16, and the row is UNCOMMON
  where the reference is RARE. A table/constant question, not a classifier divergence, so
  changing it is a separate ticket; the test pins the shipped boundary so the constant is visible.
- Also noted for a follow-up: `JOKER_TYPE_BARON` (`events_score.c`) is a hand-written rank check
  that skips the same Stone exclusion its neighbours apply.
- The inventory report lives outside the repo (scratch), because `docs/` is the corpus and an
  unindexed audit document would be invisible to the doc gate — the durable record is this
  change record plus the tests.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
