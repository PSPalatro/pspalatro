---
type: fix
status: done
area: tooling
tags: [gate, closure, fail-open]
---

# CHG-2108-verify-fix-sha-classify-before-filtering

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

`scripts/verify-fix-sha.sh --issue` is the gate AGENTS.md makes **mandatory** before
closing an issue as fixed, on the stated principle that a cited sha which is unreachable
keeps the issue open and that *"we could not confirm it"* must not read as *"it is fine"*.

In `--issue` mode it did the opposite. `scripts/verify-fix-sha.sh:165-166` classified and
filtered in the wrong order:

```bash
for c in $ALL_TOKENS; do
  resolve "$c" >/dev/null || continue          # filters prose, colour codes, words
  case " $CLAIM_TOKENS " in                     # …and the claim test, one line too late
```

The `resolve … || continue` guard ran over **every** token before the `case` that splits
claims from mentions. So a sha that was *both* a claim *and* unresolvable never became a
claim — it was discarded first. With `CLAIMS` empty, control fell to the branch that
printed `no fix claim found — nothing to gate.` and **`exit 0`**.

That is the header's own contract inverted: `:20-21` says *"A sha that cannot be verified
is reported FAILED, not skipped"*, and `check_one()` at `:119` already had exactly the
right arm —

```
FAILED  <sha>  not present in this clone — cannot verify
```

— which line 166 made unreachable. The correct code was present and dead.

## Live impact

Three closed issues, each citing shas that were classified as *mentions* and gated on
nothing:

| issue | today | after |
|---|---|---|
| #2092 | exit 0, mentions `c4b9d102 5f7f8b80 887aae9d` | **exit 1**, NO VERDICT |
| #2085 | exit 0, mentions `04b67477 c4b9d102` | **exit 1**, NO VERDICT |
| #2003 | exit 0, mentions `2f501b47` | **exit 1**, NO VERDICT |

All three closed `COMPLETED`. Their fixes do happen to be on `github/main` — but the gate
could not tell that from the case where a fix was never pushed at all, and said nothing
either way. An agent obeying AGENTS.md read that rc=0 as "safe to close".

## Approach

**Classify first, filter second.** `CLAIMS` is now built from the claim-token list
directly, unfiltered, and `check_one` judges each one — which is what makes its existing
`not present in this clone` arm reachable at last.

`MENTIONS` **keeps** the `resolve` filter, and the asymmetry is deliberate: for mentions
the filter is doing exactly its intended job, dropping prose that merely resembles a hash
out of an informational list. Moving it rather than deleting it keeps that behaviour.

**The empty-`CLAIMS` branch now distinguishes three cases instead of collapsing them:**

- claims found, all reachable → the existing `PASSED … safe to close`
- claims found, some not → the existing `FAILED … leave the issue open`
- **shas present but none in claim language → `NO VERDICT`, exit 1.** Not a pass. It says
  plainly that nothing was gated, that this is not evidence the fix is on the ref, and
  prints the `git merge-base --is-ancestor` line to run instead.
- genuinely cites nothing at all → exit 0, but with its own wording that does **not**
  borrow the success text. The old branch reused `nothing to gate` for both, asserting a
  positive safety claim it had no evidence for.

## Tasks

- [x] Reproduce on all three issues named in the report (exit 0, shas ungated)
- [x] Build `CLAIMS` unfiltered; keep the filter on `MENTIONS`
- [x] Make `check_one`'s dormant FAILED arm reachable
- [x] Split "cites nothing" from "cites something unverifiable"; only the latter exits 1
- [x] Stop the no-claim branch borrowing the success wording
- [x] Confirm a genuine reachable cite still passes (no false alarm)
- [x] Confirm `tests/unit/check_mainline_ref.sh` still green

## Verification

Regression, both directions — a fix that only ever says FAILED would be as useless as one
that only ever says PASSED:

| case | rc | verdict line |
|---|---|---|
| real sha on `github/main` | **0** | `PASSED — every cited fix is reachable …` |
| `deadbeef…` (not in clone) | **1** | `FAILED … not present in this clone — cannot verify` |
| #2092 / #2085 / #2003 | **1** (were 0) | `NO VERDICT — … That is NOT evidence the fix is on …` |

The second row is the arm that was unreachable before this change.

`tests/unit/check_mainline_ref.sh`: **OK**. `bash -n` parses; `shellcheck -S warning`
clean.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

While verifying I nearly recorded the wrong result myself. `bash … | tail -7; echo $?`
reports **`tail`'s** exit status, so the first run printed `rc=0` next to an `NO VERDICT`
block — the fix looked broken. Re-running without the pipe gave the real `rc=1`. The
number to trust came from `>out 2>&1; echo $?`, and the three-issue table above was
collected that way. A piped exit code is the shell's most reliable way to report a gate
that has just been made *louder*.

The issue's advice to callers — don't treat rc=0 as evidence, check the artefact directly
— stands for any rc=0 produced **before** this lands. Afterwards rc=0 means every claim in
claim language was verified reachable, which is the evidence it was always supposed to mean.

Not done, and out of scope: the three closed issues are not reopened here. The gate now
reports them as NO VERDICT; deciding whether any deserves reopening is a separate call, and
#2108 is about the gate, not about those closures.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]