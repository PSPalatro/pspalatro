---
type: doc
status: done
area: project
tags: [test, naming, constants]
---

# CHG-2250-hand-visible-limit

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

`HAND_VISIBLE_LIMIT` claimed to be a visibility boundary nothing read, and its "cramped at 8" story went stale when #2246 narrowed the spline (card overlap now starts at 7, measured). #2043 kept it with a corrected comment, but the name still promised a viewport — exactly the wrong-meaning magnet the issue names. The 9 test refs never asserted cramping; they size beyond-full-hand coverage (12/14/16 slots for jokers and the debug stepper).

## Approach

Rename to what it is: `HAND_FULL_SIZE` (Balatro default full hand, 8), documented as the tests' sizing baseline with nothing clipping to it. Mechanical 9-ref rename in the one suite that uses it; historical comments (draw_api rationale, input_game.c, dated records) untouched. Neither "delete to literals" (magic numbers) nor "bless the lie".

## Tasks

- [x] Rename + corrected header comment stating the true meaning
- [x] Re-point the 9 test refs; fix the two printf wordings
- [x] Suite green; full `tests/unit run` green; land via PR

## Verification

- [x] Build passes (`make clean && make`) — n/a, no buildable code touched (header constant + test + record only)
- [x] Tests pass (`make test`) — input-rail suite green; full `tests/unit run` green (see below)
- [ ] Visual verification (if UI change) — n/a, no UI touched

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

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
