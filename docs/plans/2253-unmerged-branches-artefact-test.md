# Plan: #2253 — check-unmerged-branches asks whether work landed, not how many branches exist

**Current** — the plan being implemented for #2253; once merged it is the record of the decision.
**Issue:** https://github.com/scotthawes/PSP-latro/issues/2253

## Goal

`scripts/check-unmerged-branches.sh` (run by `pre-merge-check.sh:74`) reports
`761 branches, 1388 commits` and cannot separate *landed* from *ahead*. The #2213/#2095
audit answered that question by hand — every one of the 40 branches holding unpushed
commits was already landed, by artifact presence. Teach the gate the cheap artifact
test so its finding list is the branches whose artifacts are actually missing, and the
next person does not re-derive the same answer from the same number.

## Approach

Keep the existing exit contract (0 clean / 1 findings / 2 could-not-audit) and the
`#2135` "cannot measure is not merged" rules untouched. Add a classification step
between measuring a branch and reporting it as `UNMERGED`:

1. For each remote branch with `rev-list --count base..br > 0`, compute its **distinctive
   artifacts** relative to the merge-base: the paths it *adds* (`git diff --name-status
   base...br`, status `A`) plus any `docs/changes/CHG-*.md` it touches.
2. Classify **landed-noise** if every added path exists on the base tip (cheap presence
   form, per the issue), **finding** otherwise.
3. Report the two groups separately; exit 1 only when findings > 0.

Open approach question (resolve in build, not here): **reuse vs reimplement.**
`scripts/branch_reclamation_sweep.py` already classifies landed-vs-at-risk precisely
(`git range-diff` pairing) for local branches. Options:
- **(a)** reuse it by teaching it a remote-ref mode — one classifier, no drift;
- **(b)** implement the cheap presence test independently in the gate.

(a) is the better direction if the remote-ref mode is small; (b) is less coupling but
risks two classifiers disagreeing. Decide by reading `branch_reclamation_sweep.py`'s
`classify()`/`branches()` seam first.

Performance: the gate iterates `git branch -r` (761 branches). A per-branch
`diff --name-status` is the cost; if it is too slow, gate the diff behind the
already-unmeasured filter and cache the base-side path set once per run.

## Verification

ONE command, added to `tests/unit/` as a control (the repo ships 23 such controls and
this gate currently has none):

```
make -C tests/unit check-unmerged-branches
```

The control builds a throwaway repo where a branch's change record and touched files
are **present** on base (must read landed, exit 0) and a second branch whose artifact is
**absent** (must be a finding, exit 1). Plus the issue's own acceptance: run the gate on
this checkout and confirm the finding list is the branches with artifacts missing, not
761.

## Out of scope

- Deleting branches. The audit is explicit: the classifier answers *did the work land*,
  not *does anyone still want the branch*, and a raw count would delete the `pr-*`
  family wrongly.
- The expensive blob-through-history form. The cheap presence test separates signal from
  noise; the expensive form stays an on-demand audit tool.
- Changing `pre-merge-check.sh`'s call site — same command, same exit codes.
