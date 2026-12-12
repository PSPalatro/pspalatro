---
type: doc
status: done
area: project
tags: [tests, test-debt]
---

# CHG-2296-test-source-copies

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

The CHG-2068 class, never filed ("Not filed as its own issue here... This is the finding to pick up next"; #2072 scoped itself to `test_audio.c`). Two suites asserted against copies of production code: `test_bg_tune.c` carried a self-described "Mirror of draw_ui.c bg_tune_for_state()" because the real lookup "is PSP-only and cannot be linked on host" — and the drift already happened (mirror felt `spin_speed = 0.3f`, production ships `0.0f` for BLINDS/INGAME/SHOP). `test_graphics.c:29` reimplemented `convert_8888_to_4444` (bit-identical today, nothing keeping it in sync).

## Approach

Move the `g_bg_tunes` table + `bg_tune_splash()` + `bg_tune_for_state()` from `draw_ui.c` into `src/bg_tune.c` — the module's natural home (owns BOSS/BOOSTER tunes, predicates, morph machine) and already host-linked — so the suite asserts against shipped literals; delete the mirror. `draw_api.h` declarations unchanged, no call-site churn. For graphics: delete the test's copy, link `src/quant.c` (self-contained, quant.h-declared). Residuals noted in-code, not widened: `dither_channel`/`get_closest_power_of_2` copies stay (production statics, unlinkable without touching shipped code). Docs updated where they named draw_ui.c as the table home.

## Tasks

- [x] Move tune table + lookup into bg_tune.c; delete test mirror; link quant.c; delete test copy
- [x] Mutation obligation each (table stop → suite aborts; >>4→>>5 → suite aborts); full build + run green; land via PR

## Verification

- [x] Build passes (`make clean && make`) — full PSP `make EBOOT.PBP` clean (see below)
- [x] Tests pass (`make test`) — full `tests/unit run` green; mutation obligation proven per suite (see below)
- [ ] Visual verification (if UI change) — n/a; table moved verbatim, no value touched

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
