---
type: doc
status: done
area: project
tags: [dead-code, ui]
---

# CHG-2288-remove-ui-card-ctor

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

Follow-up to #2284, which deleted the procedural renderer but deliberately left the `ui_card()` UINode constructor standing. Re-verified on this tree: zero production callers in `src/` (only the `ui.c:1182` definition and the `ui.h:237` declaration); the only callers anywhere were two assertions in `test_ui_pool.c`. A constructor that builds a `UI_CARD` node nothing instantiates, kept alive by a test that exercises it as "every builder", is the same unwired-code shape #2284 removed.

## Approach

Delete the constructor (`src/ui/ui.c`) and its declaration (`src/ui.h`); drop the two `ui_card` assertions from `test_ui_pool.c` (remaining builders still cover the pool-exhaustion contract). `UI_CARD` as a node type (`ui_def`, builder switch, layout code) untouched — separate question, per the issue's scoping note. No live doc claims the constructor (only the CHG-2284 historical record, left alone).

## Tasks

- [x] Delete constructor + declaration + two test assertions
- [x] Full PSP build + `tests/unit run` green; land via PR

## Verification

- [x] Build passes (`make clean && make`) — full PSP `make EBOOT.PBP` clean (see below)
- [x] Tests pass (`make test`) — full `tests/unit run` green (see below)
- [ ] Visual verification (if UI change) — n/a, deletion of uncalled code; no pixel path touched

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
