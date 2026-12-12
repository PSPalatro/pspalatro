---
type: decision
status: accepted
area: ui
tags: [adr]
date: "2026-10-16"
---

**Current** — accepted architecture decision record.

# ADR-0004: Per-screen node lookup owned by the router

## TL;DR
> `ui_find_by_id` honors its root: each screen gets a router-owned ID table next to its screen-root slot, and the global hash becomes hidden migration backing, then deleted.

## Context

`ui_find_by_id(root, id)` ignored `root` and searched a global hash, so every caller passed a root that meant nothing and IDs were effectively global across live screens. Registration lived in builders, storage in a file-static table, unregistration inside destroy — no single owner for uniqueness, staleness, or cross-screen collision.

## Decision

Scope lookup per screen: ID tables live in the router beside the screen-root slots (ADR-0002), looked up through the same seam. The global hash stays as hidden backing during the staged per-screen migration and is deleted with the last screen; callers never see the transition. The QA-only miss log stays as diagnostics. Lookup joins the per-screen router-test surface (build/fetch/destroy/find).

## Consequences

- Lookup and lifetime share one owner, one seam, one test surface.
- Vocabulary: screen-root slot (router storage) vs joker slot (game concept); node lookup means per-screen resolution.
- Staged migration keeps every step green and revertible.

## Alternatives Considered

- Own the global registry explicitly (uniqueness rules, collision behavior): rejected — preserves the dishonest seam and splits ownership from the router that already owns lifetime.
- Node-carried sub-tables: rejected — scatters ownership across every builder instead of concentrating it.
- Single-sweep migration: rejected — same blast-radius argument as the root wave.

## References

- [[HOME|Back to Home]]
