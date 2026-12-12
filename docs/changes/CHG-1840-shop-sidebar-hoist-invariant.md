# CHG-1840-shop-sidebar-hoist-invariant
type: doc
status: done
area: project
tags: [ui, shop, test-infra]

| Field | Value |
|-------|-------|
| Created | 2026-09-27 |
| Last updated | 2026-09-27 |
| Owner | build agent |

## Context

Opening a booster pack once left the sidebar showing only its baked textures —
the SHOP sign and every panel outline — and none of its data nodes: no score,
no chips/mult, no hand name, no cash, no "Opt". #1832 fixed it by hoisting the
sidebar draw above the substage switch in `game_draw_shop()`, the shape
`src/screen/ingame.c` already uses.

Nothing caught that, and nothing would catch a regression either. No host suite
can drive `game_draw_shop()`: it reaches `ui_draw()`, `graphics_draw_text*` and
the booster hand/item draws, all of which need GPU symbols.
`tests/unit/test_shop_screen.c` says so outright — "draw/build/update stay out
(need the full render + game link set)". So `make test` was green throughout,
including while the sidebar was broken. This is the same shape as #1828, where a
failing fixture-metadata check had disabled the check that would have caught it:
a missing capability disables the check that covers it.

## Approach

The cheap version #1840 describes: a **static property** of
`src/screen/shop.c` — the sidebar draw appears before the first
`case GAME_SUBSTAGE_` in `game_draw_shop()`. That ordering is checkable without
a GPU, and it is exactly the invariant #1832 established.

Three deliberate choices:

- **Anchor on `draw_screen_chrome(g_shop_root)`, not the bare identifier.**
  `g_shop_root` also appears in comments and in `ui_build_shop()`; matching
  those would let the check pass for the wrong reason, which is the failure mode
  a source-shape test is most exposed to.
- **Refuse a file missing either marker rather than passing it.** Renaming the
  call or restructuring `game_draw_shop()` would otherwise silently retire the
  guard while still reporting safety.
- **Prove it bites.** The check runs three control cases (a hoisted layout, the
  #1832 regression shape, and a file with neither marker) and additionally fails
  when pointed at a deliberately broken real `shop.c`. A guard that has only ever
  passed is not evidence; #1550 is the precedent for that having mattered here.

## What this does NOT catch

It is weaker than executing the draw, and the script says so in its own header.
It would **not** catch a substage that draws the sidebar and then paints over
it, or one that clears `g_shop_root` before drawing. It catches the regression
that actually happened — the sidebar draw moving back inside one substage's
branch.

A real draw harness needs stubs for `game_draw_booster_hand` and
`game_draw_booster_items` (the only two currently unstubbed;
`graphics_draw_text`/`_center` are already in `test_stubs.c`) plus a preamble,
following the existing `test_draw_gameplay_preamble.h` / `DGP_TARGET` pattern.
That is real work and is not needed to catch this regression.

## Tasks

- [x] Add `tests/unit/check_shop_sidebar_hoist.sh`
- [x] Wire it into `run:` and `.PHONY`
- [x] Three control cases, including the #1832 regression shape
- [x] Refuse rather than pass when a marker is missing

## Verification

- [x] Live file satisfies the invariant (sidebar draw line 216, first case line 220)
- [x] **Bites:** the real `shop.c` mutated into the #1832 regression shape
      (draw moved 216 -> 221) fails with `rc 1`, naming both line numbers
- [x] Restored file returns `rc 0`, and `git diff` on `shop.c` is empty afterwards
- [x] `check-test-targets` accepts the wiring (83 suites, all defined before `all:`)

## Context sync

- [x] No — change is internal, no context update needed

## Notes

**The first attempt to prove the check bites proved nothing.** A heredoc mangled
the escapes, so the "broken" file was never actually modified, the check passed,
and `rc 0` was reported for a test that had not run. Redone with a script file:
the mutation is applied to the real source, the failure is observed, and the
file is restored and diffed. A pass from a proof that did not execute is worse
than no proof, because it looks like evidence.

**This is a source-shape test and should be described as one.** It is honest
about being cheaper than a draw harness, and the limitation is in the script's
header where the next reader will actually see it, not only here.

## See Also

- [[docs/changes/CHG-1832-sidebar-visible-on-pack-open.md]] — the fix this pins
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
