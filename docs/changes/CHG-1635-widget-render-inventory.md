---
type: change
status: archived
area: graphics
tags: [chg, widget,render,inventory]
created: |
---

# CHG-1635-widget-render-inventory

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

#1635 reports three symptoms seen in the UI: buttons showing "grid patterns instead of solid
fills", widgets in "wrong colours (e.g. red when should be white)", and elements that do not match
the component-library spec. The issue asks for an inventory of the widget types, the corrupted
instances with reproduction steps, and a root cause per corruption type.

At the start of this branch none of the three had a mechanism attached. "The UI renders wrong" is
not actionable: the port draws the same widget through a dozen different paths (procedural 9-slice
quads, pre-baked carray quads, baked PNG overlays, per-widget `UI_OBJECT` draw functions), and the
symptom says nothing about which one is at fault. What the issue needed was measurement, not
another pass over the source.

## Approach

Measure the artefact out of artefacts the repository already commits. The golden frames under
`tests/integration/golden/` are the port's own framebuffer dumps, and the pre-baked textures are
committed C arrays — so a corruption can be read as pixels and as stored texels rather than
described from a screenshot. Three probes were used, all throwaway scripts run against the
committed files: an 8x8 block scan for a *pure* 4x4 pattern (the 16 phase classes carrying all the
block's variance), a 16x12 literal pixel dump, and an unswizzle of `build/generated/tex_sidebar_bg.c`.

Findings are recorded in `docs/audit/WIDGETS-1635.md` and indexed from `docs/audit/README.md`.
The audit inventories all 26 widget variants in one table (builder, draw path, reference, verdict),
and the verdicts for the widgets that are *not* corrupted are measurements too — a list that only
names defects cannot be distinguished from a list produced by not looking.

No implementation code is changed on this branch. Three of the four findings need a decision this
branch cannot make alone (`COLOR_STEPPER_BG`'s intended value; whether the chip's geometry or its
tint is the deviation; whether the port's full-size toggle is intended), and the fourth — the baked
dither — is a quantisation-policy change across `src/quant.c`, `tools/texture_quant.py`, both
bakers and the parity test that pins them together (GH #1326), which re-renders every screen. The
audit names each fix and what it would touch; the work is tracked on the board rather than landed
here.

## Tasks

- [x] Read the committed golden frame for every screen and probe it for a 4x4 pattern
- [x] Read a baked carray to separate "the asset contains the pattern" from "the GPU adds it"
- [x] Inventory every widget variant from the builders and draw functions
- [x] Name the root cause and the affected screens for each corrupted instance
- [x] Record the findings in `docs/audit/WIDGETS-1635.md` + `docs/audit/README.md`
- [x] Track the four fixes (they are not landed here)

## Verification

- [ ] Build passes (`make clean && make`) — no build input changed on this branch (docs only)
- [x] Tests pass (`python3 scripts/check-doc-index.py`, `bash tests/unit/check_doc_index_selftest.sh`, `make check-docs`)
- [x] Visual verification — the measurement *is* the visual verification: every claim in the audit
      is a pixel read out of a committed frame, reproducible with the steps in its section 1

## Context sync

- [ ] No — change is internal, no context update needed

## Notes

Not fixed here, tracked instead (the audit's section 4 names each and what it would touch):

- the 4x4 Bayer grid on flat fills (the report's headline symptom) — a quantisation-policy change,
  not a one-file patch;
- the untextured sidebar chip placeholder;
- `COLOR_STEPPER_BG`, documented brown/orange, evaluating to blue under the ABGR convention;
- the toggle, built as a button rather than the library's checkbox.

A committed golden cannot catch this class: the dither is deterministic, so every frame records a
*stable* grid and no diff ever fires. Recording that is part of the finding.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
