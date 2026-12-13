---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2085-settle-snapshot-fail-closed

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

#2003 is already implemented and correct on `github/main` (`04b67477`). This
closes a gap in it, filed as #2085 because the `CHG-2003-*` id is taken by
`CHG-2003-dispatch-worktree-owner.md`.

#2003's defect: `scripts/dispatch.py` treated "the prompt was accepted" as
success, so an agent could finish verified work, leave it in a disposable
worktree, and be reported delivered. Twice on 2026-10-01 (#1495, #1479). The fix
is `unsettled()`, a settle pass that distinguishes REACHABLE from UNSETTLED and
fails closed in both directions.

Most of it is present and verified below. The gap is at the **dispatch-time
snapshot** — the other end of the same wire, and the one the control never
expressed.

```python
rc0, out0, _ = run(["git", "ls-remote", "--heads", "github"], cwd=p["worktree"])
before = set(out0.split()) if rc0 == 0 else set()
```

If that `ls-remote` fails, `before` is `set()` — indistinguishable from a remote
that genuinely had no refs. The settle pass then compares the remote against
nothing: every ref it already holds reads as newly appeared, `now != before` is
trivially true, and a settled agent that pushed **nothing** is REACHABLE.

That is #2003's own failure — a false all-clear on a turn that ended without
delivering — and a single network blip at dispatch disables the guard for that
agent silently. `unsettled()`'s fail-closed arm covers an unreadable remote at
*settle* time (`:682`); nothing covered an unreadable remote at *dispatch* time.


## Approach

`before` becomes `set[str] | None`. `None` means the snapshot could not be taken,
and `unsettled()` returns UNSETTLED for it before reading the remote at all. The
empty set goes back to meaning only "the remote was empty", which is a real
reading a guard can compare against.

The caller prints a NOTE when the snapshot fails, so the blind window is visible
in the dispatch output rather than silent.

Deliberately not done: retrying the failed snapshot, or treating it as a fatal
dispatch error. Both are defensible, and both change behaviour beyond the defect.
A false all-clear is the thing to remove first; whether a transient snapshot
failure should also refuse to dispatch is a separate decision, and the NOTE makes
it visible for that decision.

Control: 6 → 8 cases.

- `_7` a failed dispatch-time snapshot is UNSETTLED, not a false all-clear
- `_8` the caller's own expression does not yield `set()` on failure


## Tasks

- [x] Read #2003 and check `github/main` before writing anything — most of it is
      already implemented
- [x] Verify the existing implementation in the source, not from the issue text:
      settle pass after dispatch, prompt states push-before-done, snapshot taken
      before the prompt, control wired into `make run`
- [x] Re-verify the four original cases bite (mutate, confirm failure, restore)
- [x] Find the gap: the dispatch-time snapshot fails open
- [x] Prove it by driving the real `unsettled()` against a stubbed world
- [x] Fix: `before` is `set | None`; a failed snapshot is UNSETTLED
- [x] Add control cases `_7` and `_8`; both verified to bite
- [x] 6 mutations, 6 caught, `dispatch.py` `cmp`-verified after each


<!-- The concrete steps, one per line. A record carrying unfilled placeholder
     boxes is scaffold, not a record, and check-chg-record.sh rejects it. -->

## Verification

**The gap, measured.** Real `unsettled()`, stubbed world: remote readable and
unchanged, agent `done`, nothing pushed.

| `before` | result |
|---|---|
| `set(BEFORE)` — snapshot taken | UNSETTLED — correct |
| `set()` — snapshot failed | **REACHABLE** — `reachable -- 4 remote ref(s) appeared since dispatch` |

Four refs that were already there, reported as newly appeared.

**Mutation table — 6 attempted, 6 caught.**

| # | mutation | caught by |
|---|---|---|
| M1 | snapshot-failure guard removed | `_7` |
| M2 | caller stashes `set()` on failure (the old bug) | `_8` |
| M3 | unreadable remote → REACHABLE | existing case |
| M4 | working agent → REACHABLE | existing case |
| M5 | unreadable status → REACHABLE | existing case |
| M6 | `unsettled()` always REACHABLE | 7 of 8 cases |

`dispatch.py` was `cmp`-verified byte-identical to the fixed version after every
mutation, and `python3 -c "ast.parse"` clean for both files.

**A survivor, and why it produced a second case.** With only `_7`, mutating the
caller back to `else set()` passed all cases. `_7` fed `None` in directly, so it
never exercised the line where the defect actually lived — the guard alone was
tested, not the caller that manufactures the bad value. `_8` asserts the caller's
own expression. The fix is therefore pinned at both ends, because a guard that
ignores a bad value and a caller that stops producing one are different claims
and only the second one is the fix.

**Verified present and correct in `github/main`, not taken from the issue text:**

| claim | where |
|---|---|
| `unsettled()` exists | `dispatch.py:662` |
| settle pass runs after dispatch, prints UNSETTLED/REACHABLE | `:788-798` |
| prompt states push-and-open-PR before reporting done | `:16026` |
| snapshot taken BEFORE the prompt | `:764` |
| control wired into `make run` | `Makefile:1241` |

The first four original cases were each mutated to confirm they fail without their
guard (4/4 caught, one case each), rather than being believed because the issue
says 6/6.

**Both new cases and the six originals: 8/8 pass**, via `python3` directly and
via `make check-dispatch-settle`.

### Unverified

- **The settle pass was not exercised end-to-end against a live fleet.** The
  control stubs both outside calls (`git ls-remote`, agent status); the real path
  with a real network blip is argued from the code, not observed.
- Whether a transient snapshot failure should also refuse to dispatch is left
  open — see Approach.
## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [x] No — change is internal, no context update needed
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
