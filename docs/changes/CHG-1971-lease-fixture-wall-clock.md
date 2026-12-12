---
type: test
status: done
area: project
tags: [tests, fixtures, clock]
---

# CHG-1971-lease-fixture-wall-clock

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

`make test` was **red on pristine `github/main`**, blocking every PR including
#1973. The cause was not test logic: a fixture in
`tests/unit/check_dispatch_leases.py` carried a real `expires_at` copied from an
actual claim ref, and the case asserting it was live compares against the wall
clock. That timestamp was `2026-10-01T05:01:37Z`, so the suite began failing on
its own, with no code change — the calendar was the change.

The file already knew the right pattern two fixtures below: `LIVE_UNTIL` uses
`2099-10-01`, and the neighbouring "a lease that expired in 2026 is expired" case
still passes. Exactly one fixture missed it, which is why only one case broke.

## Approach

Derive the fixture's timestamps from the clock at run time instead of copying a
real ref's dates. `claimed_at` is now six hours ago and `expires_at` six hours
ahead, so "live" is true whenever the suite runs — which is what the case is
actually about.

Deliberately **not** a sentinel like `9999-12-31`: a far-future date is stable,
but it would stop exercising the timestamp *format*, and a fixture that cannot
fail on formatting is how the next version of this bug arrives. Six hours is past
any plausible run duration and still a real timestamp.

`LIVE_UNTIL` and `EXPIRED` are untouched — they cover the two static directions
and have no schedule to inherit.

## Tasks

- Derive `CLAIM_MSG_A`'s `claimed_at`/`expires_at` from `datetime.now()`
- Point the `expires_at survives` assertion at the derived constant
- Prove the fix removes the calendar dependency rather than fixing today's date

## Verification

- [x] Tests pass (`python3 tests/unit/check_dispatch_leases.py`) — 17 passed, 0 failed
- [x] Build passes — no build change; Python-only
- [x] **Control:** with `now` forced to 2040-01-01, still 17/0 — the fixture
      tracks the clock, so the defect cannot recur on a schedule
- [x] **Control:** the pre-fix hardcoded fixture, run today, fails (rc=1) — so the
      2040 result is the fix working, not a suite that cannot fail
- [ ] Visual verification — not applicable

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

Worth generalising: **a fixture copied from real data inherits that data's
expiry.** Any test asserting "this is live" against a hardcoded timestamp is a
scheduled failure. The sibling suites in `tests/unit/` are mostly timestamp-free,
which is why they are still stable — this was the only one carrying a clock.

The control probes had to be written into `tests/unit/` temporarily (the suite
resolves `scripts/dispatch.py` relative to its own location, so a probe outside
the repo cannot import it) and were deleted in the same breath. `git status` shows
only `tests/unit/check_dispatch_leases.py` modified.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
