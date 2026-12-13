---
type: code
status: done
area: project
tags: [dispatch, leases, tests]
---

# CHG-1988-lease-fixture-restatement

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

#1988 reported that `check_dispatch_leases.py` hard-codes a lease set, so it goes
red when live lease state changes, and asked for the expected set to be derived
the way production derives it.

**The reported premise is already fixed, and was fixed by #1971** — which this
issue cites as having established the pattern. `CLAIM_MSG_A` derives both
timestamps from `now()` with a ±6h offset, and its comment says so explicitly.
The two absolute fixtures that remain cannot rot: `LIVE_UNTIL` expires in 2099
and asserts *not* expired; `EXPIRED` is in the past and asserts *expired*. No
fixture asserts a live lease against a wall-clock date, and the file shells out
to nothing. Against current `main` it is 17 passed / 0 failed, exactly as the
issue's own re-run found.

**The real defect is one layer down, and it is the reason the premise was
believed.** The test did not read live state, so it could not have gone red from
live state — but it defined its own `live_set()`:

```python
def live_set(payloads):            # in the TEST
    return {n for n, d in payloads.items()
            if d.get("payload") and not dispatch.expired(d["payload"])}
```

which is a **restatement** of the rule `propose()` applies inline at
`dispatch.py:370`. The same rule, written twice. A restatement agrees with the
code under test by construction, so it cannot catch that code changing — and
that is exactly how the `lease ` / `issue-lease ` prefix bug (#1937) shipped
with a green suite: the copy and the original diverged and nothing looked at
both.

So the premise was wrong in a way that mattered: not "the fixture rots", but
"the fixture cannot fail for the reason anyone assumed, and cannot catch the
real bug either". An agent reading a red run and editing line 165 was not
misreading so much as acting on a story the file's shape invited.

## Approach

- **`dispatch.live_lease_numbers(leases)`** — the rule, extracted from
  `propose()` into one named function carrying the reasoning that was already
  in the comment there. `propose()` now calls it.
- **The test calls that function** instead of defining its own. The alias
  `live_set = dispatch.live_lease_numbers` keeps the existing case names and
  expectations intact, so the diff stays reviewable.
- **Hermeticity asserted structurally.** The new block walks this file's own AST
  and asserts the set of `dispatch.*` attributes it calls is a subset of the
  three pure functions. `held_leases` is the only thing in `dispatch.py` that
  runs `git ls-remote`; the rule is pure, so no lease state can reach a result.
  Checked via AST rather than by grepping for `ls-remote` or `held_leases` —
  both strings appear in the file's own prose, so a text search reports a
  dependency that isn't there and misses one that is.
- **Control:** 42 extra live leases classify the same way, and the original set
  is unchanged afterwards. Asserted alongside that all 42 really are live, so
  the control cannot pass by the extras being ignored.

## Tasks

- [x] Extract `live_lease_numbers` in `scripts/dispatch.py`; point `propose()` at it
- [x] Replace the test's `live_set()` restatement with a call to production
- [x] Assert hermeticity by AST walk over the suite's own production calls
- [x] Control: 42 extra live leases change nothing
- [x] Change record

## Verification

- [x] `python3 tests/unit/check_dispatch_leases.py` — **23 passed / 0 failed**
      (was 17; +6 from the hermeticity block)
- [x] **Production output is byte-identical**: `python3 scripts/dispatch.py`
      before and after the extraction diff clean against the live fleet
      (`leases held: #1782, #1980, #1988`). The extraction is a no-op in
      production, which is the point of it.
- [x] **The suite catches the real bug.** Removing `issue-lease ` from
      `_parse_payload`'s prefix list — the #1937 bug, reintroduced in
      production — turns the suite **red on 6 checks**. Under the old
      restatement this is exactly the mutation the copy could not see.
- [x] **The restatement is caught too.** Re-inlining a local `live_set()` while
      production stays correct turns the suite red via
      "the rule under test is the production one, not a local copy" — so the
      trap this change removes cannot be walked back in silently.
- [x] `make pre-merge-check` rc 0

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- **`held_leases()` is still untested**, and that is a real remaining gap. It is
  the one function that reads the remote, so it is where a live-state bug would
  actually live — the #1937 comment records that `ls-remote` output and
  `git log -1 --format=%B` are both involved, and only the parse half is covered.
  Testing it needs a throwaway bare remote, which is what `test_issue_lease.sh`
  already builds for the writer. Not done here: it is a different kind of test
  (integration, not a pure reader pin) and folding it in would have made this
  diff about two things. Worth its own issue.
- The issue's own advice was right and is recorded here so it is not lost: if a
  case needs a fixed historical scenario, name it as a fixture constant and
  assert the *rule*. That is what the AST block does — it asserts which
  functions the suite may call, not what today's leases are.
- This is the fourth structural claim in this session that turned out different
  on inspection than the issue text said, after #1494, the #1924 vbox/zstack
  blocker, and the earlier drift table. Three of those were mine. The pattern is
  worth more than any single fix: read the code, then check whether the code is
  the thing the issue is describing, before designing against the description.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
