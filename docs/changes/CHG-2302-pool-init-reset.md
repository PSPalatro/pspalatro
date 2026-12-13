---
type: doc
status: done
area: project
tags: [tests, pool, coverage]
---

# CHG-2302-pool-init-reset

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

Split from #2299's LeakSanitizer episode. `ui_pool_init()` rebuilt the free-list without touching live slots: trees abandoned across init kept malloc'd children arrays (orphaned — the #2299 LSan fire), and a destroy-after-init pushed the same indices twice so one slot served two live nodes. Measured blast radius first: only 6 suites call init, 4 with nothing live; production calls it once at boot (`main.c:548`).

## Approach

Root fix in one place (`src/ui/ui_pool.c`): init frees every slot's children array and zeroes every slot (true reset); a `g_free_present` bitmap makes `ui_pool_free` skip already-free slots, so destroy-after-init is a safe no-op instead of a double-add. No caller changes; boot path unaffected. Teeth in `test_ui_pool.c` (h): build tree → init without destroy → destroy → drain, asserting all handed-out pointers distinct (fails on old code: 389 pops with 5 duplicate pairs).

## Tasks

- [x] Blast-radius check (6 suites, 1 production call) before touching the pool
- [x] True-reset init + double-add guard + distinctness teeth; full build + run; land via PR

## Exposed by the fix (in scope: suite must stay green)
Zeroing the pool removed load-bearing stale geometry and turned
`test_focus_reaches_each_blind_row` red: focus lands on `reroll_btn`
(`blinds.c`), which is `focusable` + self-`visible` inside the
`visible=false` reroll area that layout skips — a navigate-reachable stop
with 0,0,0,0 geometry. Production input is zone-driven (never navigates,
#1818) and `ui_update_blind_select()` already owns `focusable` per frame,
so the build-time `true` was redundant: set `false` at build, update still
enables it exactly when shown. Fault-injection bisects along the way:
free-without-memset double-frees (dangling `children`), bitmap-only passes
but keeps the leak.

## Verification

- [x] Build passes (`make clean && make`) — full PSP `make EBOOT.PBP` clean (see below)
- [x] Tests pass (`make test`) — teeth fail on unfixed code (abort at (h)), green with fix (384 distinct); full `tests/unit run` green (see below)
- [ ] Visual verification (if UI change) — n/a, pool internals + test-only addition

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
