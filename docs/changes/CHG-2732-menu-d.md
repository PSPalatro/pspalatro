---
type: doc
status: done
area: project
tags: [menu, ui]
---

# CHG-2732-menu-d

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

Wireframe D was agreed after in-game prototyping: a 220 px action tray under the logo, a square
profile, a compact language card and no social icons. The rounded corners come from #2730 (merged);
the menu golden is still frozen by #2585, so this landing was verified from captured frames rather
than goldens.

## Approach

- **`ui_menu.c`**: the action tray at `(130,212,220,44)` with PLAY/COLLECTION `62×36` and
  OPTIONS/EXIT `38×24`; the profile card `40×40` at `(72,214)` with a `28×28` button; the language
  card `80×28` at `(368,222)` with the globe and the selected language. The old footer profile,
  social X/globe images and language text are removed.
- **`ui.c`**: an opt-in drop shadow for `UI_BUTTON` leaves (`shadow_offset > 0`), matching Balatro's
  `UIBox_button` (`shadow = true`). Only the menu buttons set it.
- **Docs**: `menu.html` D updated to the shipped composition and its README row marked **agreed**;
  `main-menu.md` coordinates/elements and the component-library deviation table rewritten; the
  stale logo size (160×104) corrected to the code's 220×143.
- **Fonts**: profile on Atari Small (`FONT_ROLE_TINY`) at `1.0f`; language on Atari Small at `1.5f`;
  action labels keep the button font (`0.65f` / `0.5f`).

## Tasks

- Rebuilt the main menu layout and removed the old footer nodes.
- Added the button drop shadow and set the tray/card grey `#4F6367` with 4 px corners.
- Updated the wireframe, spec and component-library deviation.
- Captured the menu in PPSSPP after each iteration; final frame shows the agreed layout.

## Verification

- [x] In-game captures: tray, buttons, profile and language at 480×272 (2× preview)
- [x] `scripts/verify-design-artefact.sh --issue 2732` — `OK: menu.html — agreed`
- [x] `make check-docs` — pass
- [x] `make edit-gate` — ok, 41 suites in 22 s
- [x] Host suites encoding the old layout updated: `test_ui_tree` (root children, tray
      grandchildren, new rects), `test_menu_input_dispatch` (profile is a root child)
- [ ] `make landing-gate` — could-not-audit in this checkout: no bootable runtime

## Context sync

- [x] No — the change updates the design corpus itself
- [ ] Yes — updated:

## Notes

Closes #2732 and resolves the decision in #2728 (D chosen). Goldens are not re-recorded here; #2585
owns that.
