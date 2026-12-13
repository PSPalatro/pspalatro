# CHG-2161-disc-slug-in-process

**`check-disc-id-isolation.sh` shelled out to `make` once per branch: ~17.5
minutes for one step of one gate, which reads as a hang.**

**Issue:** #2161
**Branch:** `fix/2161-disc-id-in-process`

## The cost, measured on this checkout

```bash
$ time make -s --no-print-directory disc-id DISC_BRANCH=issue/1316-disc-id-guard
PSPALATRO-issue1316-guard
real  0m2.388s
```

**2.39 s per invocation**, to recompute a six-character slug — because each call
re-reads and re-evaluates the whole `Makefile`, including the
`DISC_BRANCH ?= $(shell git rev-parse --abbrev-ref HEAD)` derivation.

```bash
$ git branch -a --format='%(refname:short)' | wc -l
441
```

2.39 × 441 ≈ **17.5 minutes** for step 0e. That is why `pre-merge-check` reports
`starting` indefinitely and is mistaken for hung. It is not hung; it is working,
one `make` at a time. Two of this agent's gate runs were killed for appearing
stuck before the cause was identified.

## The fix

The derivation is **pure string handling**. `_DISC_SLUG` (`Makefile:489`) is an
awk program over the branch name with no dependency on make state, and the
shared lines are a literal list. So it is computed in-process — `awk` per
branch, no subprocess — and `make` is called **once** for the whole run, to read
`_SHARED_DISC_BRANCHES` rather than hardcoding it.

New Makefile target `print-shared-disc-branches` is that single call.

### Measured

| | before | after |
|---|---|---|
| `check-disc-id-isolation.sh` | ~17.5 min (extrapolated from 2.39 s × 441) | **7.2 s** |

The 7.2 s is the whole script, all 441 branches, collisions included.

## Proved equivalent, not assumed

`scripts/check_disc_slug_parity.sh` compares the in-shell derivation against
`make disc-id` for **every branch in the repo**:

```
disc-slug-parity: 441 branch(es), 0 mismatches — in-shell derivation equals make's
```

It takes ~11 minutes *by design* — it calls make 441 times, which is the cost
being removed from the gate. It is a one-off proof, not a gate step.

This is what makes the change safe to ship. The awk program is copied verbatim
from `Makefile:489`, and a copy is exactly the kind of thing that rots; the
parity script is what stops it rotting silently. It is not wired into
`pre-merge-check` for that reason — a gate step costing 11 minutes would recreate
the problem it is checking.

## Two mistakes worth recording

**The first version called `make` inside `id_for()`.** It read the shared-line
list per branch from a much cheaper target, which looks like the fix because the
target is small — but the *count* is what costs, so the script still took minutes.
Measured, not assumed: 7.2 s now, after hoisting the read to load time.

**An empty shared-line list must not be guessed at.** If
`print-shared-disc-branches` returned nothing, `main` would be treated as an
ordinary branch and given a per-worktree DISC_ID — turning the guard into
precisely the collision it exists to catch. It now fails loudly and says why.

## Not changed

The one remaining failure is pre-existing and not mine:

```
FAIL branches sharing a DISC_ID: PSPALATRO-rescue211-wip
```

That is another session's branch colliding on slug. It was previously invisible
because the gate never finished; **the fix makes it visible**, which is the point.
Resolving it is a separate issue about that branch's name, not this one.

**Refs:** #2161, #1316, #1302