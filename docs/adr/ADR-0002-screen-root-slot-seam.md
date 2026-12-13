---
type: decision
status: accepted
area: ui
tags: [adr]
date: "2026-10-16"
---

**Current** — accepted architecture decision record.

# ADR-0002: Screen roots migrate to the ui_screen slot seam one screen at a time

## TL;DR
> Screen-root ownership moves from per-screen globals to router-owned slots behind `ui_screen_root()` / `ui_screen_set_root()`, migrated one screen per change — never a flag-day rewrite.

## Context

Every screen owned its tree through a file-scoped global (`g_menu_root`, `g_credits_root`, …), with the router reaching them by address. Ownership, lifetime, and lookup semantics leaked across builders, and cleanup was verifiable only through full-router tests. A single commit migrating all screens would touch every builder at once with no intermediate green state.

## Decision

Introduce the slot seam in `ui_screen.c` (`ui_screen_root(id)` / `ui_screen_set_root(id, root)`, never exposing the backing array), and migrate screens individually — credits first as the proof slice. Unmigrated screens keep their globals; the header documents that only migrated screens use the seam. Each migration carries its own router-test evidence.

## Consequences

- Two ownership schemes coexist during migration; the header comment is the map, and each migration shrinks the legacy set.
- Tests target build/fetch/destroy through the seam per screen.
- No builder behavior changes; geometry stays an implementation detail behind builders.

## Alternatives Considered

- Migrate all screens at once: rejected — no intermediate green state, unreviewable blast radius.
- Expose the slot array directly: rejected — address-taking invites a second ownership scheme around the seam.
- Macro-based root alias: tried and removed — hid router-owned dereference behind call-site syntax.

## References

- [[HOME|Back to Home]]
