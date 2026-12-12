---
type: doc
status: done
area: test
tags: [gate, reachability, baseline, vacuous-pass]
---

# CHG-2124-reachability-baseline-symmetric

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | <agent> |
## Context

`scripts/check-test-reachability.py` failed only when reachability **dropped**. It
was meanwhile reporting **115/115 src modules reachable (100%)** while
`tests/unit/reachability-baseline.txt` still listed 29 modules as unreachable — the
29 rows and the 29 "now reachable" modules being the same list. `pre-merge-check.sh`
runs exactly this and passed it, so **the guard was green because it had nothing
left to guard**.

This is the same shape as `verify-fix-sha.sh`'s rc=0 (#2108, since fixed): a gate
whose green does not mean what its name says.

### Why it drifted silently

Every change that made a module reachable **improved** the graph, and the failure
condition was "got worse". Nothing rewarded clearing a baseline row, and `--update`
appeared only in the output text — so progress accumulated as a growing removable
list nobody acted on. The baseline drifted from describing the tree to describing
nothing, and nothing said so.

## What changed

`scripts/check-test-reachability.py`:

1. **The comparison is symmetric.** The baseline is supposed to describe the tree,
   so *any* disagreement is a finding:
   - a module that **was** reachable and no longer is — rot, the thing this exists
     to catch;
   - a module that **is** reachable but still listed — baseline debt, previously
     printed as "progress" and exited 0.
2. **Exit codes corrected.** `0 = baseline and tree agree`, `1 = they disagree, or
   no baseline at all`, `2 = usage or IO error`.
3. **The stale-baseline path names the one command that clears it**, and says
   plainly that this is not a failure of the change that triggered it — otherwise a
   developer reads a red gate on their own work and clears the wrong thing.

`tests/unit/reachability-baseline.txt`: regenerated, so it is now **0 rows** —
a true reading rather than a vacuous one.

### What an empty baseline means — stated in the file

A zero-row baseline means every `src/` module is **LINKABLE** from a host test. It
does **not** mean every module is **EXERCISED**. Those are different and much weaker
guarantees: a suite can link a module and run a weak stub for all of it, which is
exactly #2109 — green, linked, and not testing the thing. At 100% this gate can only
catch a module becoming unlinkable. The module docstring and the generated file's
header both now say so, because `100%` is routinely misread as full coverage.

## Verification

Measured at `github/main`, not from a remembered number.

**The 29 stale rows are detected.** Restoring the committed 29-row baseline against
the current tree:

```
❌ baseline is stale: 29 module(s) are reachable but still listed as unreachable:
     src/archive.c, src/audio.c, src/callbacks.c, … src/ui/ui_challenges.c
   Clear it in the same change:
     python3 scripts/check-test-reachability.py --update
rc=1
```

The listed set is identical to the 29 in the issue. Under the old code this exited
**0**.

**`--update` clears it, and the result is stable.** `baseline written: … (0 modules)`,
then a re-run is `✅ baseline and tree agree`, and a second `--update` is a no-op.

**Both directions bite** — verified by real mutations, not by reading the diff:

| mutation | result | reported |
|---|---|---|
| baseline lists a reachable module (`src/graphics.c`) | **rc 1** | `❌ baseline is stale: 1 module(s) are reachable but still listed` |
| baseline empty + `../../src/main.c` unlinked from `tests/unit/Makefile` | **rc 1** | `❌ reachability dropped for 26 module(s) that host tests could reach before` |
| restored | rc 0 | `✅ baseline and tree agree — no module lost reachability, none gained` |

The second row is the guard's **original** purpose, and it is the one that would have
been easy to break while making the check symmetric. `src/main.c` was chosen because
it was found to be a graph root — removing it takes 26 modules with it — so the drop is
unambiguous rather than masked by another path reaching the same file.

Worth noting honestly: an earlier attempt at this control removed a link to
`src/graphics.c` and reported a *stale-baseline* failure rather than a drop, because
`graphics.c` is still reachable by other paths. That test was measuring the wrong
thing, which is why the module above was located by probing which unlink actually
reduces the reachable count.

## Not done

- **No attempt to make the gate stronger than linkability.** Closing the distance
  between "linkable" and "exercised" is #2109's problem, not this issue's. The fix
  here is to stop the guard from reading as if it did that job.
- **The roots count (177 → 195 → 191 across #2032/#2033/#2072) was left alone.** The
  docstring's method paragraph is still accurate, as the issue notes.
- **The 29 modules were not added to any test.** They are already reachable; the
  baseline was simply no longer describing that.

## Residual risk

This gate now fails on debt rather than on rot alone, so a developer whose change made
a module reachable sees a red `pre-merge-check` on work that is otherwise correct. That
is intended — the issue's argument is that the debt must be cleared in the same change
that earns it — but it will be noticed, and the diagnostic names the exact command so
the response is one line rather than an investigation.