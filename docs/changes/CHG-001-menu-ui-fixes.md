---
type: change
status: archived
area: ui
tags: [chg, menu,ui,fixes]
created: |
---

# CHG-001-menu-ui-fixes

| Field | Value |
|-------|-------|
| Created | 2026-07-04 |
| Last updated | 2026-07-04 |
| Owner | <agent> |
## Context

Menu sub-page UI issues found during audit:
- Challenges content overflows panel (274px needed, 242px available)
- Settings toggles lack d-pad navigation links
- Run Setup has copy-paste dead code and missing bounds clamp
- Dead function `ui_small_panel()` in menu.c

## Approach

Surgical fixes to each ScreenDef file:
1. Challenges: reduce item `min_h` 11→9, panel padding 6/45→4/35
2. Settings: add `id_str`, `nav_up`, `nav_down` to all 5 focusable entries
3. Run Setup: remove double-set of rs_stake_area, remove phantom rs_btn_row lookup, add CLAMP on sel_back
4. Menu: delete unused `ui_small_panel()` function

Plus commit pending asset PNG regenerations and constant refactors (CARD_WIDTH/HEIGHT, BOOSTER_WIDTH/HEIGHT) from the other session.

## Tasks

- [x] Audit all menu sub-page UIs
- [x] Fix Challenges overflow
- [x] Fix Settings navigation links
- [x] Fix Run Setup dead code and bounds
- [x] Remove unused function
- [x] Commit with asset regenerations + constant refactors

## Verification

- [x] Build passes (`make clean && make DEBUG=1`)
- [ ] Visual verification via PPSSPP (Challenges list fits, Settings navigable)

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
