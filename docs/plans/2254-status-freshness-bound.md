# Plan: #2254 — a freshness bound on docs/STATUS.md's stamp

**Current** — the plan being implemented for #2254; once merged it is the record of the decision.
**Issue:** https://github.com/scotthawes/PSP-latro/issues/2254

## Goal

`scripts/doc-status.py --check` verifies the stamp is *internally consistent* — the sha
exists and the build number is that sha's commit count — but not *fresh*. A consistent
week-old stamp passes. #2103 and #2237 were both "regenerate STATUS.md" a week apart,
each closed by hand, and the issue recurs on every merge because no gate sees it. Add a
freshness bound so the recurring hand task becomes a red gate with a one-command remedy.

## Approach

In `main()`, in the `--check` branch, after the existing consistency problems, add one
freshness problem when the stamped sha is too far behind the integration tip:

```
bound_commits = <N>                  # named constant, see below
behind = int(git("rev-list", "--count", f"{sha}..{mainline_ref()}"))
if behind > bound_commits:
    problems.append(...)             # states the bound, the measured distance, and the remedy
```

`mainline_ref()` already exists (resolves `refs/remotes/github/main`). Measured on
2026-10-12, the drift was **~37 commits/day** (stamp `1deeafc5` v3446 → tip `ced4cae6`
v3483 in one day), so commits and days are interchangeable at that rate.

**Open judgement — the value of N (the one genuinely ambiguous thing).** The issue says:
start from the observed rate (two regenerations a week) and pick a bound *an order of
magnitude inside the pain, not at it*. The pain is ~7 days ≈ 260 commits. Proposal:
start at **N = 120 commits** (~3 days), which fires well before a week but not on every
merge, and state in the failure message that it is derived from the observed ~2/week
cadence — so tuning it is a one-line change with its rationale attached. Confirm or
adjust N during build; the number is the decision, the mechanism is mechanical.

Failure message must be self-explaining, per the issue's third verification bullet:

```
[FAIL] docs/STATUS.md's stamp is 213 commits behind github/main (bound 120 — derived
       from the observed ~2 regenerations/week). Regenerate: python3 scripts/doc-status.py
       (or: make status)
```

## Verification

ONE command, added to `tests/unit/` as a control (this gate currently has no control;
`pre-commit-checks.sh:184` runs it as `hard`):

```
make -C tests/unit check-doc-status
```

The control builds a throwaway repo (or a fixture STATUS.md) where the stamp predates
the bound (must fail, exit 1), a regenerated/current stamp (must pass, exit 0), and a
stamp whose sha is absent (existing behaviour, still exit 1 — no regression).

## Out of scope

- Auto-regenerating STATUS.md. `--check` stays offline and read-only; the remedy is a
  printed command, not a side effect.
- Changing what the figures *mean* (the judgement prose on the page is not derived).
- The `gh`-dependent queue counts — `--check` must keep working with no network.
