# CHG-1889-shop-draw-harness
type: test
status: done
area: project
tags: [ui, shop, test-infra]

| Field | Value |
|-------|-------|
| Created | 2026-09-28 |
| Last updated | 2026-09-28 |
| Owner | build agent |

## Context

#1832: opening a booster pack left the sidebar showing only its baked textures
-- the SHOP sign and every panel outline -- and none of its data nodes. The fix
hoisted the sidebar draw above the substage switch in `game_draw_shop()`.

#1840 pinned that ordering as a **source-shape** test
(`tests/unit/check_shop_sidebar_hoist.sh`), because nothing could execute
`game_draw_shop()` on the host. A source check cannot see a substage that draws
the sidebar and then paints over it, or one that clears `g_shop_root` first.
This executes the function instead.

## Approach

`tests/unit/test_draw_shop.c` links against the real `src/screen/shop.c` and
calls it. Two of the draw entry points are **recording** stubs
(`test_draw_shop_stubs.c`) that append to a call trace rather than drawing, so
the assertion reads:

    draw-shop: sidebar hoisted above the substage switch across 3 substages
    (last substage trace=[1,2])

`1` is `draw_screen_chrome(g_shop_root)`, `2` is `game_draw_booster_items()`.
Order is the invariant, not mere presence: #1832's failure was a substage
reaching its own draw with no sidebar at all.

The two draw entry points record; the other 31 stubs exist only to link. Which
is `game_draw_booster_hand`/`_items` and which are the rest is marked in the
stub file, so a future reader does not mistake scaffolding for assertion.

### The precondition that fakes a pass

`game_draw_shop()` guards the draw with `if (g_shop_root)`. A harness that
forgets to set a root links, runs, and reports success while observing nothing
-- the exact failure this suite exists to catch, one level down. The first
working prototype did precisely that: `sidebar_drawn=0`, `rc 0`, green.

So the suite **asserts the precondition**: with a null root the draw must not
happen. If that check ever fires, every other case in the file is vacuous and
says so. `g_shop_root` is set for each substage before driving.

## Sizing, measured rather than estimated

The spike behind #1889 found this needs **33 stubbed symbols**, not the ~2 a
casual reading of `src/screen/shop.c` suggests. Signatures come from seven
headers; `game_draw_item_button` alone takes 6 arguments. Four are globals with
concrete types (`struct TexCoords g_deck_tex_coords[15]`, `int g_shop_bg_tex[2]`)
where a looser stub is a redefinition error rather than a link error, which is
why the stub file says to copy real signatures rather than approximate them.

The substage that exercises the path is `GAME_SUBSTAGE_SHOP_BOOSTER_HAND`
(`src/screen/shop.c:930`) -- **not** `..._NO_HAND`, whose branch does not call
`game_draw_booster_items()`. Choosing by name yields a green test proving
nothing. The test names the source line in a comment for that reason.

## Tasks

- [x] Record call order from `game_draw_shop()` via stubbed draw entry points
- [x] Assert the sidebar draw precedes the substage draw
- [x] Assert the `g_shop_root` precondition so no case can pass vacuously
- [x] Cover all three shop substages, not only the one that calls the stub
- [x] Prove it bites on the #1832 regression shape
- [x] Wire into `TEST_TARGETS`, the build rule and `.PHONY`

## Verification

| Check | Result |
|---|---|
| healthy source | `rc 0`, trace `[1,2]` -- chrome then substage |
| **real `shop.c` mutated into the #1832 shape** (draw 216 -> inside `SHOP_MAIN`) | **`rc 1`, 4 checks fail**, naming the booster substage and both booster substages by index, each with its trace |
| restored source | `rc 0`, `git diff` on `shop.c` empty |
| `check-test-targets` | OK -- 84 suites, all wired and defined before `all:` |
| `make test` | see below |

The mutation row is the acceptance criterion #1889 set: the spike had not
demonstrated it, and it does now, twice -- once against the first working
version and again after the summary-trace change.

## Context sync

- [x] No -- change is internal, no context update needed

## Notes

**`#1840`'s source check is kept.** The draw harness is strictly stronger, but
the shell check costs nothing to run and fails faster, with a failure message
that names both line numbers.

**The maintenance cost is real and is why this is separate from #1840.** These
~150 lines of stubs must be updated whenever a signature in the shop draw path
changes. #1889 exists so that cost is paid knowingly rather than discovered
mid-debug.

**Three stubs that look like assertions are not.** `draw_screen_chrome` and
`game_draw_booster_items` record; everything else no-ops. The suite also guards
against a subtler version of the same trap: if the substage branch stops calling
`game_draw_booster_items()` entirely, the "expected the booster substage branch
to run" check fails rather than the suite passing on a trace with only a `1` in
it.

## See Also

- [[docs/changes/CHG-1840-shop-sidebar-hoist-invariant.md]] -- the source-shape
  check this makes executable
- [[docs/changes/CHG-1832-sidebar-visible-on-pack-open.md]] -- the fix under test
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
