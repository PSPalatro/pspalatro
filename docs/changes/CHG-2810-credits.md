---
type: doc
status: done
area: project
tags: [ui, credits, splash, attribution]
---

# CHG-2810-credits

| Field | Value |
|-------|-------|
| Created | 2026-12-10 |
| Last updated | 2026-12-10 |
| Owner | build agent |

## Context

The boot splash and the Credits page did not say where the project's source
lives, and the Credits page named only "the PSP-latro team" and PSPSDK. The
port depends on a wider set of work — the PSPSDK/pspdev toolchain, the PSP
homebrew community, PPSSPP for emulation, and the linked libraries — and none of
it was credited.

The repository currently sits under a personal GitHub handle, and the maintainer
does not want that name printed in the game. The source reference therefore has
to be a single value that can change without touching either screen.

## Approach

- New `src/project_info.h` (included from `global.h`):
  - `PSP_LATRO_GITHUB_URL` is deliberately empty until a public, non-personal
    handle exists.
  - `pspalatro_source_label()` returns the URL when set, otherwise
    `"Source on GitHub"`.
- Splash (`src/draw_ui.c`): a source line fades in with the subtitle, below
  "A Balatro PSP Port".
- Credits (`src/screen/credits.c`): rebuilt as a 440×234 panel with two 204px
  columns.
  - Left: project, original author/publisher, "The PSPalatro authors", the
    shared source label, asset provenance, fan disclaimer.
  - Right: PSPSDK/pspdev, PSP homebrew community, PPSSPP (hrydgard and
    contributors), libraries (libvorbis/libogg, libzip, zlib, bzip2, liblzma,
    mbedTLS, newlib, stb), LOVE for the original game.
  - A single-column fallback keeps the attribution and disclaimer if the
    two-column row cannot be built.
- Layout trap found while testing: `ui_create_subpage_panel()` centres its
  children vertically, and the vbox measures its height from the flow but does
  not subtract the centring offset. A zero-height hbox consumed the panel's
  remaining height, so the panel grew to 409px (off-screen). The row declares
  `min_h=174` and the panel declares 234, which keeps the measured height at
  ~232 and inside 272.
- `test_subpage_chrome` now includes `credits.c` and asserts the panel geometry,
  the two-column row, exactly one source label, one "not affiliated" line, one
  Back button, and that the shipped label is the fallback (no personal handle).

## Tasks

- [x] Add the shared source constant/helper.
- [x] Splash source line.
- [x] Two-column credits with attribution, homebrew and libraries.
- [x] Update `docs/design/specs/credits.md`.
- [x] Host test for the credits layout and source label.
- [ ] Card retest: splash and credits render inside the screen.
- [ ] Re-record the `title` and `credits` goldens (PPSSPP was held by another
      session; both screens changed pixels).

## Verification

- [x] `make edit-gate` (7 suites)
- [x] `test_subpage_chrome`
- [ ] Card: splash shows "Source on GitHub"; credits fits on one page
- [ ] `make golden-update --screens title/credits` once PPSSPP is free

## Context sync

- [x] No — internal attribution text, no context change
- [ ] Yes — updated:

## Notes

Setting `PSP_LATRO_GITHUB_URL` to the eventual public URL updates both screens;
no other edit is needed. The credits page has no clickable link (the PSP has no
browser), so the URL is text only.

## See Also

- Issue #2810 — this change.
- [[docs/design/specs/credits|Credits screen]]
- `src/project_info.h`
