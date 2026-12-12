---
type: doc
status: done
area: design
tags: [component, library, docs]
---

# CHG-2716-component-library-sync

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

`docs/design/component-library.md` calls itself the single source of truth but had drifted from the
code in 13 places, including three that would mislead a build:

- the back-button glyph (`←` the font lacks), 
- the sidebar width (126 documented, `SIDEBAR_W` is 100),
- a button texture (`TEX_BUTTON_BEVEL`) that is generated and never drawn.

It also duplicated the Score badge / Sub-box / Money box / Blind panel block, and its modal colour
(`COLOR_DARK_GREY`) disagreed with the shipped fill.

## Approach

Correct the document to what ships:

- **Buttons:** `0.7f` text, `min_h 26`, `COLOR_TEXT_PRIMARY`, `TEX_ROUNDED_RECT_WHITE`, 1px
  `#555555` unfocused border, 1px + 3px focus border, ±3% focus pulse; the main-menu table follows.
- **Back button:** `"< Back"`, with the #1753 reason.
- **Panels:** `COLOR_MODAL_BG` (charcoal), reference minima marked as not enforced, and the shadow
  split between subpage panels (`0x90000000`) and other containers (`0x60000000`).
- **Sidebar:** `100×272` panel, 126×272 texture scaled into it.
- **Labels/tabs:** title `1.0f`; tab height `24`.
- **Duplicates:** the second component block is deleted; one note says the four sidebar components
  are `hybrid`.

Two small code changes make the document's rules true rather than merely stated:

- `COLOR_MODAL_BG` was a stale alias to `COLOR_DARK_GREY` and unused. It now carries the shipped
  `0xFF413B2B`, and `ui_common.c` uses it instead of the raw literal (no visual change).
- `ui_draw_button()` was an unreferenced second renderer with different values; deleted.

## Tasks

- Corrected the 13 values/behaviours and removed the duplicate section.
- Named the modal colour and used it; removed the dead renderer.

## Verification

- [x] `make check-docs` — ok
- [x] `make edit-gate` — ok (5 suites, 35 s)
- [ ] `make landing-gate` — could-not-audit in this checkout: no bootable runtime

No pixel change: the colour's value is unchanged and the deleted function had no callers.

## Context sync

- [x] No — the change is the context document itself
- [ ] Yes — updated:

## Notes

Closes #2716. This was the last finding from the review; the remaining open issues are the
pre-existing ones (#2689, #2684, #2682, #2680, #2676, #2671, #2658, #2656, #2655).
