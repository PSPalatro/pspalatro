---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2531-sample-wireframe-colours

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-21 |
| Last updated | 2026-10-21 |
| Owner | build agent |

## Context

Four colours in the wireframes were invented in the first pass and flagged provisional: the card face,
the booster pack, the table, and the zone shadow. Every other colour in the drawings was sampled from the
device or taken from the game's own tables, so these four were the only place where a reviewer could not
tell a measurement from a preference.

## Approach

Sampled from the reference's colour tables rather than from a screenshot, because the reference states
the value and a screenshot states the value *after* the background behind it:

| surface | invented | sampled | source | RGBA4444 |
|---|---|---|---|---|
| card face (shop, joker) | `#20202C` | `#424E54` | `G.C.SET.Joker` (`globals.lua:368`) | (64,64,80) |
| booster pack | `#243B2E` | `#646EB7` | `G.C.BOOSTER` (`:314`) | (96,96,176) |
| table (play area) | `#22303A` | `#374244` | `G.C.BACKGROUND.C` (`:401`) | (48,64,64) |
| zone shadow | `rgba(0,0,0,.25)` | `#22222222` | `G.C.UI.TRANSPARENT_DARK` (`:357`) | alpha 2/15 |

Quantisation is truncation to the high nibble, the convention the rest of the palette table already uses.
Two results worth noting: the pack is **blue**, not green, and it survives 4444 at (96,96,176) — a value no
other surface in the design reaches. The table (48,64,64) is distinguishable from the frame (48,64,80) by
its blue channel alone.

## Tasks

- [x] Four values replaced in `panel-by-phase.html` and `shop-overlay.html`
- [x] Four rows added to the palette table in `sidebar.md` §6.3, with source and 4444
- [x] `wireframes/README.md`: "Provisional" replaced by "Colours", which now says nothing is a guess
- [x] Zone tint `rgba(0,0,0,.22)` unified with the sampled transparent dark

## Verification

- [ ] Build passes (`make clean && make`)
- [ ] Tests pass (`make test`)
- [ ] Visual verification (if UI change)

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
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
