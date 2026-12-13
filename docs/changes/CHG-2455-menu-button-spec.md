---
type: doc
status: done
area: ui
tags: [change, ui, menu, components, 643, 2455]
---

# CHG-2455-menu-button-spec

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

`docs/audit/COMPONENTS-643.md` finding **C4** (2026-08-06, spec-vs-implementation audit,
classed *cosmetic*) reports that the main-menu buttons measure **106×36 at `text_size`
0.65f** against the component library's **100×20 at 0.75f**, with a scale pulse of
**1.05** against the spec's **1.03**.

The audit warns its own citations are as-of its date, so the finding was re-verified
against the integration line (`github/main`, `c5736d63`) before any action. It still
reproduces, exactly:

- `src/ui/ui_menu.c` — `B_W 106`, `B_H (PILL_H - PAD_V * 2)` = `44 - 8` = **36**,
  and each button built with `text_size 0.65f` (`MK_BTN`).
- `src/screen/menu.c` — the focused-button scale target is **1.05f**.

The two figures the finding names are not the whole story, though, and that is what
decides the fix. The component library states its button size as a **minimum**
("Min width 100px", "Min height 20px"), and 106×36 is *above* both — so the size is not
a contract violation at all. The genuine deltas are the text size and the focus scale.
And the pill row is deliberate, not drift: commit `f379b719` ("fix(menu): restore
pill-based button layout") reinstated it after an attempt to move the menu to per-button
tiered sizes, and `docs/design/specs/main-menu.md` already documents `1.05f` as an
intentional main-menu value. The gap C4 identifies is therefore a *documentation* gap:
the deviation exists on purpose and was never written down.

## Approach

Amend the spec rather than the code — option (b) of the issue.

The component library's own §8 Agent notes permit a screen to "override specific
colours/sizes via node properties if a screen needs variation". An override is allowed;
an *undocumented* one is the finding. So the fix is to record the main-menu variant in
`docs/design/component-library.md` §1, adjacent to the standard action button it
deviates from:

- **Size** `106×36` — a conformant override (`≥ 100×20`), with height derived from the
  row's 44px pill (`B_H = PILL_H − 2·PAD_V`).
- **Text size** `0.65f` — the row's compact type, in step with the menu's other text.
- **Focus scale** `1.05f` — main-menu focus feedback, as the screen spec states.

Matching the code to the spec (option (a)) was rejected for two reasons. First, the
100×20 figure is a floor and the buttons already clear it; shrinking them to exactly the
floor would be conforming to a number the spec never fixed. Second, the main-menu screen
spec wants *taller* buttons than the standard (its tiered design was 30–34px high), so
forcing 20px would contradict the screen's own spec to satisfy a minimum it already
meets.

`docs/design/specs/main-menu.md` was also corrected: its layout diagram, coordinates
table, and "Button sizing hierarchy" still described the pre-`f379b719` per-button
design (120×34 / 88×30 / 136×34) that the pill row replaced, and it called `1.05f` "per
spec" when the component library says `1.03f`. Both now describe the pill row and point
at the recorded deviation.

No source is changed, so no pixels move.

## Tasks

- [x] Re-verify C4 against `github/main` (`ui_menu.c` 106×36/0.65, `menu.c` 1.05)
- [x] Measure the text-fit headroom at both sizes to test the "0.65 is required to fit" hypothesis
- [x] Record the deliberate deviation in `docs/design/component-library.md` §1
- [x] Correct the stale button geometry in `docs/design/specs/main-menu.md`
- [x] Write this change record and its `INDEX.md` row

## Verification

- [x] C4 reproduces on `github/main`: buttons `106×36` at `0.65f`, focus scale target
      `1.05f`
- [x] Text-fit measurement (host, shipped `.fnt` metrics via `tests/unit/test_text_fit.c`):
      the longest label, "COLLECTION", measures 58.5px at 0.65 in a 106px button and
      67.5px at 0.75 in a 100px button — both fit, so 0.65 is a style choice, not a fit
      constraint. This is why the deviation is recorded rather than "fixed" by resizing.
- [x] `make -C tests/unit run` green
- [x] `make pre-merge-check` green
- [x] Golden: no pixels move (docs-only change), so `menu:0` / `title:4` are unchanged
      and need no re-record

## What I did not establish

- Whether the pill row is the *better* visual than the screen spec's original tiered
  design. The revert (`f379b719`) is the authority that the pill row is current, and
  this change records that intent rather than re-litigating it. A future issue can
  decide the visual question; nothing here forecloses it.
- The other stale rows in `docs/design/specs/main-menu.md`. The logo entry (`160×104`)
  and the language row (`414,250`) also disagree with `ui_menu.c` (logo `130,20,220×143`;
  language `404,246,76×22`). They are outside C4's button scope and were left untouched;
  they are noted here rather than silently carried.
- A PPSSPP visual check. No pixels changed, so there is nothing new to see; the
  measurements above are the evidence.

## Context sync

- [x] Yes — updated:
  - [x] `docs/design/component-library.md` — §1 now records the main-menu button row's
        deliberate deviation (the acceptance's requirement)
  - [x] `docs/design/specs/main-menu.md` — button geometry and focus-scale note corrected
        to the implemented pill row
  - [ ] `docs/project/CONTEXT.md` — no key file or constraint changed
  - [ ] `docs/project/REFERENCES.md` — no doc added or removed
  - [ ] `docs/project/WORKFLOWS.md` — no build/test/deploy command changed
  - [ ] `docs/ARCHITECTURE.md` — no layer change

## Notes

- The component library's button size is a minimum, which is the crux of the call: a
  button larger than the minimum is conformant, so C4's "106×36 vs 100×20" framing
  overstates the drift. The real deltas are text size and focus scale.
- `hover_feedback.h` also defines `HOVER_ZOOM_SCALE 1.05f`, so the main menu's focus
  scale is consistent with the codebase's other hover feedback, not an isolated value.
- Option (a) was genuinely feasible — the buttons would still pass the text-fit audit at
  0.75 in 100px — so this was a judgement call, not a forced one. The deliberate-revert
  history and the library's minimum semantics decided it.

## See Also

- [[docs/design/component-library|Component Library]] — §1, the recorded deviation
- [[docs/design/specs/main-menu|Main Menu]] — the screen spec, corrected here
- [[docs/audit/COMPONENTS-643|COMPONENTS-643]] — finding C4, the source of this issue
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
