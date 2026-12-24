---
type: doc
status: done
area: project
tags: [chg, sidebar, ui, 2737, 3019]
---

# CHG-3019-sidebar-container-rects

Issue: https://github.com/scotthawes/psp-latro/issues/3019

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

#2737's component path is shipped, but the element table in `src/ui/sidebar.c`
still stored absolute screen rects from `sidebar.md` Appendix A. Each element was
therefore positioned independently of its §6.1 band container, and moving a band
would not have carried its occupants.

## Approach

- Store every row in `s_sidebar_elements[]` as a band-local inset: `x`/`y` are
  offsets from its band's origin, `w`/`h` fit inside the band.
- Add `sidebar_resolve_element()`; `sidebar_element()` and `sidebar_element_at()`
  resolve the row against `sidebar_band_rect()` and return the absolute
  `SidebarElement.r` every caller uses. Geometry is byte-identical: the old
  absolute value equals the band origin plus the new inset for every row.
- Update `src/ui/sidebar.h` and `docs/design/specs/sidebar.md` Agent notes so the
  band-relative source of truth is documented. Appendix A remains the resolved
  runtime geometry.

## Tasks

- [x] Convert the 47 element rows to band-relative insets.
- [x] Resolve insets against `sidebar_band_rect()` in both accessors.
- [x] Update sidebar.h / sidebar.md wording.
- [x] `test_sidebar` host suite passes with identical geometry.
- [x] `make edit-gate` and landing gate (`--no-pixels`) before handoff.

## Verification

- [x] `make -C tests/unit test_sidebar && ./test_sidebar`: pass (including
      `one element table — clusters per §6.2, every rect inside its band`).
- [x] `clang-format` on staged changes: clean.
- [x] `python3 scripts/check-doc-index.py`, `bash scripts/check-context.sh`,
      `python3 scripts/check-docs-portable.py`, `bash scripts/check-chg-record.sh`.
- [x] `make edit-gate --base origin/main`: ok.
- [x] `GOLDEN_RUNTIME=.../PSPalatro make landing-gate LANDING_GATE_ARGS=--no-pixels`: ok.

## Context sync

- [x] Yes — updated:
  - [x] `docs/design/specs/sidebar.md` (Agent notes now state element rects are
        band-relative and resolved by the accessors)
  - [x] `src/ui/sidebar.h` / `src/ui/sidebar.c` comments

## Notes

No pixel or golden change: every resolved rect is identical to the previous
absolute table. No baked asset or `SIDEBAR_BAKED=1` path was touched.

## See Also

- [[docs/design/specs/sidebar|Sidebar spec]]
- [[HOME|Back to Home]]
