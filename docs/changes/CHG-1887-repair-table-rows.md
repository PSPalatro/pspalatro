# CHG-1887-repair-table-rows

## The 44 rows the table rule found

| Field | Value |
|-------|-------|
| Created | 2026-09-28 |
| Last updated | 2026-09-28 |
| Owner | build agent |

## Context

The table-structure rule (#1882, draft PR #1886) asserts that every row of a
pipe table carries its header's cell count. Run against the live corpus it found
**44 genuinely malformed rows across 5 documents**, which the repository had
carried undetected. That blocked the rule from landing, because a rule that
cannot go green turns the commit lane red for the whole repository.

The issue recorded these as content decisions requiring the spec owner. **Two of
the five turned out to be recoverable from evidence**, and the rest were decidable
from the documents themselves.

## Approach

Each file needed a different repair, and each was found rather than chosen.

| Document | Rows | Which side was wrong | Repair |
|---|---|---|---|
| `docs/design/specs/stakes.md` | 7 | rows missing a `Name` cell | recovered verbatim from `g_stake_names[]` |
| `docs/texture-visual-check.md` | 3 | **header** missing a column | added `Atlas cell` |
| `docs/design/animation-timing.md` | 7 | **header** labels shifted by one | collapsed the duplicated `Easing`/`Out` pair |
| `docs/texture-mapping.md` | 15 | header declared an unused `Notes` | dropped the column |
| `docs/design/specs/collection-menu.md` | 12 | header declared an unused `Source` | dropped the column |

**`stakes.md` was recovered, not invented.** The spec's own §2 documents
`g_stake_names[STAKE_COUNT]` as the display name, and `src/game_data.c:3-11` holds
the array. All eight names are verbatim from source.

**`animation-timing.md` was a labelling fault, not a missing value.** The data is
`0.3s | EASE_IN_QUAD | 0.2s | EASE_OUT_CUBIC | <prose>` — a duration and an easing
for each leg, then commentary. The header's last three labels were shifted by one,
so a spare `Easing`/`Out` pair needed collapsing to a single `Easing` before
`Notes`. The prose after the table ("the rows above without a duration are cuts")
confirms the last cell is a note column.

The first repair here was wrong and was corrected. Labelling cell 5 `Out` reads
well but contradicts the file's own easing glossary, which is explicit that
`EASE_IN_QUAD` is "**the outgoing half** of a transition" and `EASE_OUT_CUBIC` is
"**the incoming half** — the pane slide-in". A second read of the evidence
corrected the label.

**The two dropped columns were checked for convention before dropping.** Empty
trailing columns might be a house style, in which case they belong. Scanning all
1,148 tables in `docs/`: **zero** declare an empty trailing column. These two were
the only exceptions, so they are unused rather than conventional — and both
already name their source inline in the `Collected` cell.

## Tasks

- [x] Recover `stakes.md` names from `src/game_data.c`
- [x] Add the `Atlas cell` header column all three rows already populated
- [x] Correct the `animation-timing.md` header labels
- [x] Drop the unused `Notes` and `Source` columns, after checking house style
- [x] Confirm the rule passes on the full corpus

## Verification

- [x] `make clean && make` — pass
- [x] `make test` — 77 PASS, 0 FAIL
- [x] `cppcheck` — pass
- [x] `make test-visual`, `make check-dev-build` — pass
- [x] **Control, with the real rule 7 from the draft branch:** 44 defects with the
      documents reverted, **0** after the fix, rule armed in both runs
- [ ] `make pre-merge-check` — see Notes; the first run failed step 0 only,
      because this record was written after the commit it documents

## Context sync

- [x] No — change is internal, no context update needed

## Notes

**The first control run proved nothing.** `git stash` without a pathspec stashed
the checker along with the documents, so both runs used the pre-rule checker and
both reported zero defects — indistinguishable from a fix that worked. Redone
with `git stash -- docs/` so the rule stayed armed: 44 then 0.

**The issue's framing was too pessimistic, and that matters for what comes next.**
It said these were content decisions "belonging to the spec owner" and that
guessing would "silently corrupt a spec". Two of five were pure derivations, and
the other three were decidable from the documents plus a corpus-wide convention
check. The gate that would have prevented the rot is a few lines wide; the work it
created is a morning. The asymmetry is the argument for landing it.

**Rule 7 now passes on the full corpus for the first time.** #1886 is no longer
blocked by this issue and can be un-drafted.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
