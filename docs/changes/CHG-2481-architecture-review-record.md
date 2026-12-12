---
type: doc
status: done
area: project
tags: [change, audit, architecture]
---

# CHG-2481-architecture-review-record

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

Three architecture reviews ran on 2026-10-19 — the in-game sidebar, card movement, and the baked
imagery pipeline. Each rendered an HTML report into the OS temp directory; the first two produced a
spec (#2463, #2472), the third produced findings but no route. The specs carry the route each effort
takes; they do not carry the candidates it rejected, and the reports are ephemeral.

## Approach

Record all three reviews in `docs/audit/ARCHITECTURE-REVIEW-2026-10-19.md`: module maps, the mechanism
each review found, and a verdict table for every candidate (taken / rejected for now / rejected
outright) with the reason. Index it in `docs/audit/README.md`.

The audit corpus's own convention applies: a dated filename is the status, so no per-file status
marker is added.

## Tasks

- [x] Write the review record with both module maps and both mechanisms
- [x] Verdict table for all ten candidates, including the explicit rejections
- [x] Index row in `docs/audit/README.md`

## Verification

- [x] `make check-docs` passes: the document is reachable, linked, and every backticked path resolves
- [x] Doc-only change: no code, no goldens, no tests

## What I did not establish

- The HTML reports themselves are not committed. The diagrams are the part prose reproduces worst,
  so a future reader gets the candidates and reasons but not the before/after visuals.

## Context sync

- [x] No — the audit corpus index is the only context file affected, and it is updated here.

## Notes

The value of this record is the rejection column. A future review that re-suggests collapsing the
top band, one-declaration-per-element, or a sequence-as-value should find here that each was ranked
and deferred, not missed.

## See Also

- [[docs/audit/ARCHITECTURE-REVIEW-2026-10-19|Architecture review — 2026-10-19]]
- [[docs/README|Documentation Map]]
