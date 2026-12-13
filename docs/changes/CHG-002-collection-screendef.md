---
type: change
status: archived
area: ui
tags: [chg, collection,screendef]
created: |
---

# CHG-002-collection-screendef

| Field | Value |
|-------|-------|
| Created | 2026-07-04 |
| Last updated | 2026-07-04 |
| Owner | <agent> |
## Context

Collection overlay category view (select Jokers/Tarots/Planets/Decks) was built with manual `ui_vbox()`/`ui_button()` calls. All other menu sub-pages (Settings, Run Setup, Challenges, High Scores) already use ScreenDef declarative format. Converting Collection category view for consistency and reduced manual tree-building code.

## Approach

Replace 40-line `ui_coll_build_category()` function with a static `ScreenDef[]` array + `ui_build_from_def()` call:

1. Shared `post_build` callback (`cat_btn_post_build`) for the 4 category buttons — reads `n->userdata` to determine category index, calls `coll_discovered_count()`/`coll_total_count()`, sets `n->text` with `ui_pool_fmt()` for dynamic discovery counts
2. Static defs for modal VBOX, title, 2 spacers, 4 category buttons, and Back button
3. Added `#include "ui/ui_def.h"` to ui.c

## Tasks

- [x] Create ScreenDef array for category modal + children
- [x] Add shared post_build callback for dynamic category labels
- [x] Replace manual builder function body
- [x] Build passes (`make clean && make DEBUG=1`)

## Verification

- [x] Build passes (`make clean && make DEBUG=1`)
- [ ] Visual verification via PPSSPP (Collection category buttons show discovery counts, d-pad navigation works)

## Notes

- List view (`ui_coll_build_list`) and detail view (`ui_coll_build_detail`) remain manual — too dynamic/runtime for static ScreenDef arrays
- Profile overlay (`ui_build_profile_overlay`) is another candidate for future ScreenDef conversion

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
