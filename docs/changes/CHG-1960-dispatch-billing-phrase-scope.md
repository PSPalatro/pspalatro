---
type: change
status: done
area: project
tags: [chg, tooling, herdr, dispatch]
created: |
---

# CHG-1960-dispatch-billing-phrase-scope

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | owner |

## Context

`scripts/dispatch.py` classifies an issue as unfixable-by-agent when its title
**or body** contains billing language (`NEEDS_HUMAN_PHRASES`: "spending limit",
"payment", "billing", "account-wide", "invoic"). The intent is right — #1532 is a
billing refusal and no agent can patch it — but the scope is too wide.

An issue that merely *discusses* a billing failure is hidden from the fleet.
#1956 is the live case: it documents that #1532's billing refusal was a
misdiagnosis, and the word "billing" in that explanation was enough for the
dispatcher to file a real, agent-workable CI defect under "needs a human, never
dispatched". It sat there until someone read the skip list.

The classifier's own comment argues for bluntness on the grounds that a
mis-classified issue "costs one refused dispatch". That reasoning is backwards for
this case: the cost is not a refused dispatch, it is **work that never gets
picked up at all**, and nothing surfaces it.

## Approach

Match the phrases against the **title only**. A billing problem is identified by
being *about* billing, which is what the title states; the body is where an issue
explains why some other belief about billing was wrong.

Labels are unchanged and still checked against the whole issue: `billing`,
`account`, and `ci-billing` remain authoritative regardless of prose, so an issue
carrying the right label is still never dispatched by mistake.

## Verification

- [x] `python3 -m py_compile scripts/dispatch.py`
- [x] **Positive control**: #1956 moves from "needs a human, never dispatched" to
      the normal pool. This is the case the change exists for.
- [x] **Negative control**: #1532 is *still* listed as "needs a human, never
      dispatched". Reverting the scope without this check would turn the fix into
      a hole that dispatches the one issue no agent can solve.
- [x] Existing lease-reader suite still passes.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
