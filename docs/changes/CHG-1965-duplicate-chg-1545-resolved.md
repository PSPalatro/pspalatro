# CHG-1965-duplicate-chg-1545-resolved

## What

`docs/changes/CHG-1545-boss-rule-parity.md` → `docs/changes/CHG-1976-boss-rule-parity.md`,
with its H1, `Issue` field and INDEX row re-keyed. `docs/changes/INDEX.md` no longer
carries id 1545 twice.

No record was merged away, and no record was deleted — the audit survives intact under
its own id.

## Why

#1965 reported the duplicate and deliberately declined to guess the fix, listing three
options. The history settles which one applies.

## What the history says

Both records self-declared `Issue: #1545`, so this was a scaffold slip, not a stale
INDEX row:

| record | added by | PR | commit date | subject |
|---|---|---|---|---|
| `boss-rule-parity` (audit) | `cdecc363` | #1546 | 2026-09-18 00:26 | audit answering #1539's open parity question |
| `boss-rules` (fix) | `8988d6b5` | #1552 | 2026-09-18 01:12 | the predicate fix, closing the audit's version question |

The audit landed **46 minutes before** the fix, so it did not collide with work that
came later — it was filed under an id that would be claimed next.

The two are genuinely one investigation, not one piece of work. The audit's own
`Origin` row reads "#1539 left the parity question open; this audit answers it", and
its two **Solid** findings — The Serpent's hand-shape restriction, and Chicot not
being exempt — are exactly the defects the fix repairs. #1545's Context row credits
it: "The parity audit (`docs/design/specs/boss-hand-rule-parity.md`, #1546) found four
ways `game_util_can_play_hand()` differs from the reference".

## Why #1976 and not #1539

`CHG-1539-boss-warning.md` already holds #1539, and `check-chg-record.sh` rule 2
states the constraint directly:

> A second landing of one issue needs its own issue: the id *is* the issue number,
> and a collision here is indistinguishable from the double-claim this rule exists
> to catch (#1551)

One issue holds one record. #1539 was therefore not available, and re-filing the audit
there would have traded one duplicate for another — verified, not assumed: doing so
produced `duplicate ids: ['1539']` in this INDEX before being reverted.

So the audit was given its own issue, #1976, and #1545 keeps the fix. The audit/fix
distinction survives rather than being merged into a single record.

## Verified

- `git show main:docs/changes/INDEX.md | awk -F'|' '/^\| [0-9]/{gsub(/ /,"",$2); print $2}' | sort | uniq -d` → **empty**. 1545 was the only duplicate on main; it is now the only one gone.
- 1976 → 1 row, 1545 → 1 row, 1539 → 1 row.
- Renamed with `git mv`, so history follows the file.

## What this does not do

It does not add a guard for already-landed duplicates. #1965 asked whether one is
worth having, and the branch-local design of `check-chg-record.sh` is correct as it
stands — a main-targeted duplicate check would need its own issue and its own
decision about *when* to run, and folding it into a rename would hide that choice.
This change fixes the instance and records why; the class is still ungated.

It also does not claim the gate would have caught this. The gate judges only what a
branch adds, which is why a duplicate that landed once was never examined again.