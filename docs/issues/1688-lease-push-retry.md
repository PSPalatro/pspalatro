---
type: issue
status: closed
area: transport
priority: p1
tags: [issue, transport, retry]
date: 2026-09-20
---

# #1688 - Lease Push Retry

**Historical** — a closed issue's record, kept for the thread from the fix back to its cause.

## TL;DR
> Retry claim push once when transport leaves the ref unset.

## Problem
The claim push would fail silently when the transport left the ref unset, with no retry mechanism.

## Solution
Added a single retry when the transport leaves the ref unset (GH #1624).

## References
- [[HOME|Back to Home]]
- [[boards/project-board|Project Board]]
