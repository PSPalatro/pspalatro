---
type: fix
status: done
area: project
tags: [tooling, fleet]
---

# CHG-1981-dispatch-no-double-prompt

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

`scripts/dispatch.py` snapshots the fleet once, before any prompt is sent. So
within one run — and across runs in the same sitting — an agent dispatched
earlier in the loop still reads `idle` and gets paired again.

The second prompt does not queue behind the first. It **redirects the turn in
flight**, so the agent works the later issue and the earlier one is left leased
with nothing running on it. That orphan is invisible afterwards: the lease is
held, the agent is busy, and no step of the dispatcher reports a failure.

Observed twice on 2026-10-01, both caught only by reading the agent back:
`herdr agent read d2` showed `Redirected current turn`, leaving #1966 leased and
unworked; the same shape orphaned #1979 a few minutes later.

## Approach

`execute()` now re-reads each agent's live status immediately before prompting,
and skips an agent this run has already dispatched. `current_status()` returns
`None` when the status cannot be read — an unreadable status is never treated as
`idle`, since that is the direction which produces the orphan.

Each skip prints the claim command so the skipped pairing is still actionable by
hand rather than silently dropped.

## Tasks

- Re-read agent status per proposal in `execute()`, via a new `current_status()`
- Skip an agent already dispatched by the current run, printing the claim command
- Add `tests/unit/dispatch_double_dispatch_control.py` and wire it into `run`
- Prove the test fails when the guard is removed

## Verification

- [x] Tests pass (`make -C tests/unit check-dispatch-no-double-prompt`) — rc=0
- [x] **Control:** the same test against a `dispatch.py` with both guards removed
      reports 2 prompts and `ORPHANED=1979`, exit 1 — so the green run is the
      fix working, not a test that cannot fail
- [x] Build passes — Python and Makefile only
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

The first attempt at the control did not discriminate: it disabled only the
already-dispatched guard, and the live-status guard independently caught the
second prompt — so fix and revert both showed one prompt. A control that passes
twice is not a control. Both guards had to be removed for the reverted copy to
reproduce the double-prompt.

Worth noting the sibling failure this sits next to: the dispatcher also never
consults `gh pr list`, so it proposed #1829 and #1964 while PR #1972 was open
for both. That one is **not** fixed here — the open-PR predicate needs its own
change and its own issue, since it is a different missing check rather than a
stale snapshot.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
