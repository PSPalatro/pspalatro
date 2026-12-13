---
type: change
status: archived
area: build
tags: [chg, rewire,orphaned,test,suites]
created: |
---

# CHG-1056-rewire-orphaned-test-suites

| Field | Value |
|-------|-------|
| Created | 2026-08-15 |
| Last updated | 2026-08-15 |
| Owner | <agent> |
## Context

#857's headline coverage — joker effects + event actions — was claimed by the
v1.5 milestone but never actually executed: `test_joker_effects.c` and
`test_events_actions.c` exist in `tests/unit/` but are referenced nowhere in
`tests/unit/Makefile`. Commit `1b3a1e3` wired `JE_TARGET`/`EACT_TARGET` and
reported 63 PASS; commit `b028005` (2.5 h later, an unrelated bg_tune commit)
silently deleted both targets while rewriting the `all:` line. The test files
survived; the wiring did not. Because every `all:`/run-loop/clean list was a
separate hand-edited enumeration, and CI is disabled by policy (CHG-1025),
nothing caught it for 5 days.

## Approach

1. **Re-wire the orphaned suites.** `JE_SRCS`/`JE_TARGET` and
   `EACT_SRCS`/`EACT_TARGET` re-added with the automated_events unity TU link
   set (`automated_events.c` + `$(EVENTS_CHILDREN)` + `game.c` +
   `game_poker_eval.c` + `game_items.c` — the post-#957 form of the source set
   the test-file headers document: the events files were split out of
   `automated_events.c` in `32e884a`, so they now link as separate TUs, same
   as `AE_SRCS`/`ES_SRCS`).
2. **Kill the parallel enumerations.** New `TEST_TARGETS` list is the single
   source of truth: `all:`, `run:` and `clean:` all derive from it, so a suite
   can never silently drop out of the run/clean loops while still building.
3. **Determinism coverage (optional AC).** `test_rng_determinism.c` extended
   with a `game_util_shuffle_deck` Fisher-Yates test: same seed → identical
   permutation, output is a true permutation (every card exactly once), and a
   different seed → a different order.

## Verification

- `make -C tests/unit` — 56/56 suites build clean
- `make -C tests/unit run` — 56/56 suites pass (incl. new
  `test_joker_effects` + `test_events_actions` + extended RNG determinism)
- Top-level `make test` / `make dev` / `make -j8` require the PSPSDK toolchain
  (not present on this host); the change touches only `tests/unit/` + docs.

## Context sync

- [x] No — change is internal to tests/unit, no context update needed

## Notes

- Why the tests no longer use the pre-#957 minimal header build line: the
  events cluster split (`32e884a`, #957) moved the unity includes from
  `automated_events.c` into `main.c`, so the suites now need the same
  explicit link set as `AE_TARGET`/`ES_TARGET`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
