---
type: doc
status: done
area: ui
tags: [menu, input, bug]
---

# CHG-2769-menu-nav

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

Reviewing the menu screens, the main menu's layout matches its agreed wireframe
(`docs/design/wireframes/menu.html`, variant **D**: tray 220×44 under the logo, PLAY/COLLECTION
62×36, OPTIONS/EXIT 38×24, a 40×40 profile square at (72,214), an 80×28 language card at
(368,222)). What did not match is its **navigation**:

```c
play->nav_left = collection;  // and the four tray buttons wrapped among themselves
profile->nav_right = play;    // nothing ever points AT profile
lang->nav_left = collection;  // nothing ever points AT lang
```

`Profile` and `Language` were both drawn, both `focusable`, and both **unreachable**: every nav
link stayed inside the tray's four buttons. A player could never focus either control, so the
profile and language screens could not be opened from the menu.

## Approach

One left-to-right ring over **every** focusable control, in screen order:

```
Profile (500) → PLAY (100) → OPTIONS (200) → EXIT (300) → COLLECTION (400) → Language (700) → Profile
```

The tray's own order is unchanged, so the #1477 hazard (LEFT from COLLECTION lands on EXIT, whose
CROSS exits the app) is still the same and still pinned.

## Tasks

- [x] `src/ui/ui_menu.c`: one ring; `profile->nav_left = lang`, `play->nav_left = profile`,
      `collection->nav_right = lang`, `lang->nav_right = profile`
- [x] `tests/unit/test_menu_nav_chain.c`: a LEFT-walk must visit every focusable node in the tree;
      the chain test pins the new order and the #1477 mine
- [x] `docs/changes`: this record

## Verification

- [x] Build passes (`make -j8 EBOOT.PBP`)
- [x] `test_menu_nav_chain` passes — "all 6 focusable menu controls reachable by LEFT-walk"
- [x] `edit-gate --budget 300` — see the PR
- [ ] Owner's look — menu d-pad: Profile and Language now focusable

## Context sync

- [x] No — the wireframe's layout is unchanged; this is the input graph it implies

## Notes

- The audit also dumped the UI tree of the menu sub-screens (options, run setup, settings, credits,
  high scores) looking for off-screen or zero-size focus stops: none. The remaining candidates for
  a visual pass are the options screen's Back row (its container is 183 px wide under a 280 px
  list) and the run-setup bottom row, where the seeded-run control and PLAY share x ≈ 180–218.
  Both need the owner's eye before a change, since neither is provably wrong from the rects alone.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
