---
type: change
status: archived
area: project
tags: [chg, v16,research]
created: |
---

# CHG-1054-v16-research

| Field | Value |
|-------|-------|
| Created | 2026-08-15 |
| Last updated | 2026-08-15 |
| Owner | <agent> |
## Context

v1.5 shipped 35/35 issues (milestone closed) and the board is green. This is the
research round that seeds v1.6 (PSP-26 / #1054): five threads — parity depth,
real-hardware verification, code health, performance, feel gaps — run with the
same method as the 2026-08-07 gap audit that produced v1.5. RESEARCH ONLY: no
`src/`/`tests/` changes; deliverables are the audit doc, the roadmap, and filed
issues.

## Approach

1. Orient (openlore + prior audits/roadmaps) — read `CODEBASE-GAP-2026-08-07.md`,
   `parity-audit-825.md`, `feature-parity.md`, `code-health.md`,
   `performance_profile_2026-08.md`, `animation-requirements.md`, v1.5 git history.
2. Three parallel reviews (structural / deep-risk / test-CI) across the v1.5
   changes (feel wave, save.c modularisation, stats/collection/endless/stickers,
   perf fixes).
3. Fresh `psp-gprof` profile (menu + ingame) after the bg_swirl cheap-out to
   quantify #1047 and find the new top hotspot.
4. Every finding cross-checked against git history so nothing already-done was
   re-filed (Ceremonial Dagger bounds, save-slot polling, PNG duplication,
   collection 12/12 count, audio silence gate, bg_swirl all verified resolved).

## Outcome

- `docs/audit/V16-RESEARCH-2026-08-15.md` — full audit with file:line evidence,
  priorities, acceptance criteria.
- `docs/roadmaps/v1.6.md` — 17 stories, 5 workstreams + verification, phased.
- 17 GitHub issues filed in milestone **v1.6**: #1056–#1072 (test-suite
  regression, high-scores write-only, per-deck stake column, voucher/booster
  discovery, full_deck save edge, event-queue eviction, audio-on perf,
  real-HW bench catalog, collection stickers, settings parity, save robustness
  r2, xmult drift, debug_log split, dither batching, idle seconds clock,
  hygiene batch, god-function/generated split).
- Board mirrors: Multica PSP-31–PSP-47 (status todo).

## Verification

- Fresh profile numbers recorded in the audit (bg_swirl 21.3 %→9.1 % menu,
  24.5 %→0.26 % ingame; audio silence 17.1 %→4.7 %; audio-ON 37–52 % new
  hotspot; save polling absent).
- Gates: `make dev` ✅ · `make -j8` ✅ · `make test` ✅ · `make pre-merge-check` ✅
  (docs-only change; builds re-run to confirm).

## Files

- `docs/audit/V16-RESEARCH-2026-08-15.md` (new)
- `docs/roadmaps/v1.6.md` (new)
- `docs/changes/CHG-1054-v16-research.md` (new, this record)

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
