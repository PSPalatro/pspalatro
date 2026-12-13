---
type: doc
status: done
area: project
tags: [dead-code, render, docs]
---

# CHG-2284-remove-ui-card

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

`src/ui/ui_card.c`'s procedural renderer (`ui_draw_card`, `ui_draw_card_back`, `ui_draw_card_placeholder`) had zero call sites in `src/` — yet ARCHITECTURE.md, `card_render.c` and `card_rendering.md` §6/§9/§14.5 all described it as a live fallback, and a 993-line suite guarded it. The diagrams README carried it as its one open question (memory measurement); the caller-less reality answers it by removal.

## Approach

Delete the file, its three `ui_screens.h` decls, the `main.c:82` unity include (deliberate, ScreenDef-untouched — ALLOW_MAIN_C), and the UICARD suite + wiring (`make targets` regen). Rewrite the doc claims in place: ARCHITECTURE.md dispatcher + SSOT rows, `card_rendering.md` §9 as a retirement record (not a design), §14.5 as resolved, diagrams README question answered. Historical prose (CHG records, #2129 narratives) untouched. `ui_card()` node constructor left alone — separate dead API, separate decision.

## Tasks

- [x] Delete code + decls + include + suite + wiring
- [x] Fix all live doc claims (incl. SVG text, XML-validated)
- [x] Full PSP build + full `tests/unit run` green; land via PR

## Verification

- [x] Build passes (`make clean && make`) — full PSP `make EBOOT.PBP` clean (see below)
- [x] Tests pass (`make test`) — full `tests/unit run` green with one fewer suite (see below)
- [ ] Visual verification (if UI change) — n/a, deletion of unwired code; no pixel path touched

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
