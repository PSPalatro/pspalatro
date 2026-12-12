---
type: change
status: done
area: test
tags: [chg, tests, menu, coverage]
created: |
---

# CHG-1939-menu-draw-test

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

`src/screen/menu.c` was the worst-covered file in the host suite at 1.2% of 160
lines (measured in #1930), and the gap was invisible to every gate: the golden
tests and `make pre-merge-check` exercise the menu by *looking at the rendered
frame*, which is precisely what neither can do. A regression in `game_draw_menu()`
could ship under a fully green gate as a subtly wrong screen.

#1939 asked for one file, one bounded test, no percentage target, and named the
approach explicitly: link the real `menu.c` the way #1933 linked the real
`shop.c` (the DWSHOP stub set), not the stubs-`test_ui_screen_router.c` style.

## Approach

`tests/unit/test_menu_draw.c` + `tests/unit/test_menu_stubs.c`, linked against
the real `src/screen/menu.c`. The driver calls `game_draw_menu()` directly; the
stub file records what it observed.

Two recording details worth recording, because both were found the hard way:

- **`draw_menu_title_card()` is `static` in menu.c**, so a same-named stub in
  another TU is a *different symbol* and silently records nothing — the first
  version of this suite linked, ran, and reported 8 failures caused entirely by
  that. The title card is instead detected by intercepting the graphics calls it
  makes (`graphics_set_texture(TEX_8BIT_DECK_HIGH)`, and the `"BALATRO"` text
  draw). Same for the transition fan, which draws via
  `graphics_draw_rotated_quad`.
- **The title card *is* drawn under `GAME_SUBSTAGE_MENU_RUN_SETUP`.**
  `menu_substage_replaces_menu()` gates `ui_draw(g_menu_root)`, not the title
  card, which sits above the guard. The first version of the RUN_SETUP assertion
  expected no title card and failed against correct code; the expectation was
  wrong, not the source.

Link set is `test_menu_draw.c test_menu_stubs.c test_stubs.c src/screen/menu.c`
only — no `ui.c`/`ui_menu.c`. The stub set already provides every symbol
`menu.c` reaches for, and linking the real ones produced 8 duplicate-symbol link
errors (the DWSHOP suite links `ui.c` because `shop.c` needs `ui_find_by_id`;
`menu.c` needs nothing that is not already stubbed).

What the suite asserts: the null-root guard, the splash full-screen takeover,
`menu_substage_replaces_menu()` over all 15 menu substages, the per-substage
overlay routing (options / settings / collection / …), the title-card and logo
ease-in over their 150- and 138-tick windows, `g_menu_entry_tick` advancing, and
the transition fan (shuffle text under tick 15, card backs after).

## Tasks

- [x] `test_menu_draw.c` driver over the real `game_draw_menu()`
- [x] `test_menu_stubs.c` recording stub set (DWSHOP pattern)
- [x] Wire `MD_TARGET` into `TEST_TARGETS` and the build rule
- [x] Negative control: prove the suite fails when menu.c logic is broken
- [x] `make test` green
- [x] `make pre-merge-check` green

## Verification

- [x] Tests pass (`make test`)
- [x] Negative control, measured on a scratch copy of menu.c and restored
      afterwards (`git diff` empty after restore). Three mutations, all caught:

      | Mutation to `src/screen/menu.c` | Result |
      |---|---|
      | `menu_substage_replaces_menu()` → `return false` | 3 checks fail, exit 1 |
      | null-root guard `if (!g_menu_root)` → `if (false)` | SIGSEGV, exit 139 |
      | splash `return;` after `game_draw_splash()` removed | 1 check fails, exit 1 |

      The null-root mutation is worth noting on its own: the suite *segfaults*
      rather than reporting a clean failure, because the draw runs against a NULL
      root and the process dies inside the very call the precondition check
      guards. A gate that dies still fails — but it fails as a crash, not a
      diagnostic, so this control is what proves the guard is load-bearing.
- [ ] Build passes (`make clean && make`) — PSP toolchain not present in this
      environment; `make pre-merge-check` reports the psp-build steps as skips
      (see notes).
- [ ] Visual verification (if UI change) — no pixels changed, so not required.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

No production code is touched: `src/screen/menu.c` is byte-identical to
`github/main` after the negative controls were reverted.

Pixel-level behaviour (the exact UVs, colours and positions of the title card and
the transition fan) is deliberately **not** claimed — that needs a runtime
(PPSSPP) and remains the golden tests' job. This suite covers the *structure* of
the draw: which paths fire in which substage, that the guards still bite, and
that the tick animation advances.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
