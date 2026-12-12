---
type: change
status: archived
area: project
tags: [chg, chg,phases]
created: |
---

# CHG-1551-chg-phases

| Field | Value |
|-------|-------|
| Created | 2026-09-18 |
| Last updated | 2026-09-18 |
| Owner | build agent |
| Issue | #1551 |

## Context

The change-record gate refuses a branch whose record id already exists on the mainline, and the id
*is* the issue number — so an issue whose work lands in two changes cannot record the second landing,
and the refusal arrives at commit time, with the record, its H1 and its INDEX row already written.

Measured twice in one session, both legitimate: a docs correction (`CHG-1539-boss-warning.md`) and
then the feature for #1539; the audit of a defect (`CHG-1545-boss-rule-parity.md`) and then its fix.
#1551 raised the options — a gate that understands a phase marker, per-phase issues, or leaving it
with the escape documented — and this change is the answer to that raise, which is **not** the
option it first looked like.

## What changed

**Only the failure message.** Rule 2a's logic is untouched: a same-id record is still refused. Its
message now carries the resolution —

```
CHG id <n> already exists on main as <file> — the id is the issue number, so a second landing of
one issue needs its own issue: file it, then key the record to that one (the guard stays fail-closed)
```

— plus the script's header rule list and the prose in `docs/project/GIT_WORKFLOW.md`, which now
state the resolution and the two workarounds that do not hold.

## Why the obvious fix was rejected, which is the substance of this record

The first version of this change **loosened 2a**: accept a same-id record when the base's same-id
record is a *different file*, on the reading that "same id, different slug" means a second landing.

`tests/unit/check_chg_record_merge.sh` case 6 says otherwise, and it is right. Its state is exactly
that signature — the branch adds `CHG-2000-other-slug.md` while main holds `CHG-2000-main-record.md`
— and its assertion is *"an id already used on main passed the gate through a merge"*. The two
situations are **indistinguishable from the record alone**, so accepting the second landing accepts
the collision: the signature is also what the retired counter-numbered duplicates looked like
(`CHG-005-run-setup-layout.md` beside `CHG-005-sprite-poc.md`), which is the failure this rule was
written for. A guard cannot be loosened to admit a case it cannot tell from the case it exists to
catch, and the repo's own test was the thing that said so.

The repo already has the answer, and it is cheaper than any gate change: **a derived issue**. The
second landing gets its own issue, filed first, and the record is keyed to that. That is what should
have happened in both measurements — and the reason it did not is a workflow step, not a missing
gate feature, which is why this change is a message rather than a mechanism.

## Verification

- **`tests/unit/check_chg_record_merge.sh`: OK** (its own teeth-check note, run against the pre-fix
  script, is preserved). It **failed** against the loosened version of this change — case 6 — which
  is how the design error above was found; that failure is the evidence for the revert.
- **The diff against `main` is comments plus one string.** `git diff --stat` reports 13 insertions /
  3 deletions in `scripts/check-chg-record.sh`, and filtering the diff for non-comment lines leaves
  exactly the one changed `fail` message. No rule, no branch and no exit path moved.
- A six-check harness, one scratch git repository per case (the script resolves its repository from
  its own location, so one tree can only exercise one state), run in **both arms**:

  | check | state | pre-change | this branch |
  |-------|-------|-----------|-------------|
  | A | same id, different file on the base | refused (`rc=1`) | refused (`rc=1`) |
  | A-msg | the refusal names the resolution | **missing** | present |
  | B | the same filename the base already has | refused | refused |
  | C | a first landing for an id not on the base | passes | passes |
  | D | a branch adding no record | refused | refused |
  | E | two records for one id in one branch | refused | refused |

  The harness asserts its own coverage (`HARNESS BUG: n checks ran, expected 6`), because a
  guard-change proof that silently ran nothing would otherwise read as a pass.
- `PSP_LATRO_SKIP_CPPCHECK=1` on the gate: no C/H file is touched, and the pre-commit fast lane ran
  unskipped (record check included, since a first landing for #1551 needs no exemption).

## Limits

- The change is messaging only, so it removes no protection and adds none. A session that ignores the
  message still hits the same wall — the point is that the wall now names the door.
- The `PSP_LATRO_SKIP_FAST=1` route documented in `GIT_WORKFLOW.md` still commits a branch that the
  pre-merge gate will refuse; that asymmetry is stated there rather than removed, because the gate's
  fail-closed behaviour is deliberate.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
