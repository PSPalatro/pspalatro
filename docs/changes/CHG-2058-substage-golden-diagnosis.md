---
type: doc
status: done
area: project
tags: [goldens, render-test, diagnosis, capture]
---

# CHG-2058-substage-golden-diagnosis

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-11 |
| Owner | build agent |

## Context

#2058 lists six armed substages with a render slot but no golden, and splits the
closing work in two: **diagnose** the two black captures (slots 17, 18), then
re-record all six on a machine with a deployed runtime (#1063).

The issue reports both 17 and 18 as rendering black at 9 distinct pixel values. A
runtime is present on this machine, so rather than reason from the code I captured
both slots and measured them.

## What the captures actually show

| slot | screen | distinct RGB (issue) | distinct RGB (measured) | verdict |
|---|---|---|---|---|
| 17 | `GAME_SUBSTAGE_DECK_INFO` | 9 (black) | **3,686** | **not black** |
| 18 | `GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS` | 9 (black) | 9 | reproduces |

**Slot 17's "black capture" does not reproduce.** Built at `RENDER_TEST_SCREEN=17`
and dumped, the frame is a legible deck-info overlay — the `Full`/`Base` toggles, the
card grid, the `Close` button — at 3,686 distinct colours against 16,126 for the
`menu` golden. Two consecutive builds agree. Whatever produced the 9-colour frame was
a build or environment state that no longer holds on `github/main`; the arm is sound
and this screen needs only a re-record.

**Slot 18 reproduces exactly**, at 9 distinct colours. The cause is narrow and
located:

`src/screen/menu.c:310-312` draws the ceremony's dark overlay as

```c
float alpha = CLAMP((float)t / 30.0f, 0.0f, 1.0f);
graphics_draw_solid_quad(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
    graphics_make_color(0, 0, 0, (int)(255 * alpha)));
```

so the fade reaches `alpha = 1.0` at tick 30 — fully opaque black over the whole
screen, cards included — while the hand-off to `game_start_run()` is at tick 55
(`src/input/input_menu.c:874`). **Ticks 30–55 are opaque black by design.**

The render-test arm pinned the capture at **tick 54**, inside that window. So the
draw path is not broken and the route is not broken; the camera was aimed at the one
stretch of the animation that is black on purpose, and a blank frame acquired a real
`sha256`. That is exactly the trap the issue's own closing warning describes.

Measured, not assumed: at tick 54 the frame is 9 colours. Re-pinning to tick 20 (past
the 15-tick `Shuffling...` text, inside the 8-card deal, fade ~36% opaque) raises it
to 4,370 — the fade is applied and the transition branch demonstrably runs.

## What I did not fix, and why

At tick 20 the frame is no longer black but the cards still do not appear: the band
where the fan is drawn (y≈215–250) measures a mean brightness of 32/255 and reads as a
darkened menu, with no card backs in it. One guard remains unproven — the card loop is
wrapped in `if (g_tex_handles[TEX_8BIT_DECK_LOW] >= 0)` (`menu.c:296`), and the boot
log carries `"msg":"all load paths failed"` for a texture key. I ran out of budget
before instrumenting that to a conclusion.

So I reverted the tick change rather than ship it. A pin that turns a black frame into
a *wrong* frame is not a fix — it is the same failure one step later, and it would
have made the capture look resolved. The diagnosis is the deliverable; the fix needs
the texture question answered first.

I also reverted an experimental change to the `t / 30` fade ramp. Slowing the shipped
ceremony's fade to make a test capture legible alters the game to suit the test, and
the fade reaching full black before the hand-off may well be intended.

## Tasks (capture half, 2026-10-11)

- [x] Capture slot 17 with a real runtime and measure it
- [x] Capture slot 18 and confirm the black frame reproduces
- [x] Locate the cause for slot 18 (`menu.c:310`, opaque from tick 30; hand-off at 55)
- [x] Establish that the arm's tick-54 pin is what aimed the capture at the black window
- [x] Revert both speculative fixes rather than ship an unproven one
- [ ] Answer the `TEX_8BIT_DECK_LOW` question, then re-pin and re-capture
- [ ] Re-record all six slots (#1063)

## Verification

| | claim | how |
|---|---|---|
| slot 17 | not black | 3,686 distinct RGB, legible overlay, two builds agree |
| slot 18 | reproduces | 9 distinct RGB, matching the issue |
| slot 18 cause | fade opaque 30→55 | `menu.c:310` `alpha = t/30`; `input_menu.c:874` hand-off at 55 |
| slot 18 pin | tick 54 is inside it | arm pinned 54; tick 20 → 4,370 colours, fade present |
| slot 18 fix | **not landed** | tick-20 frame shows no cards; reverted |

No code change is carried by this record. `make pre-merge-check` passes on the tree as
it stands (docs-only change).

## Notes

The issue's framing is half right in a way worth correcting on the record: it lists
slots 17 and 18 symmetrically as "captures are BLACK". Only 18 is. Slot 17 draws, and
its 9-colour reading came from a state that does not reproduce on `github/main` — so the
work for 17 is a re-record, not a diagnosis, and anyone picking up #1063 should not
spend time on 17 looking for a bug.

The generalisable lesson is the one #2058 already states: a blank frame with a real
`sha256` is the unarmed-slot trap in a better disguise. Slot 18 is a third variant —
not an unarmed slot, but an arm aimed at the wrong *tick*, where the screen is
legitimately black.

## The capture half — landed 2026-10-11

The diagnosis half above closed by saying the re-record was the work that remained,
and calling it "hardware-blocked (#1063)". **It is not hardware-blocked**: it needs a
deployed runtime and an emulator, both of which the emulator lane has. Slots 13-17
were captured and committed; the sweep is now 25/25.

| screen | slot | distinct colours | notes |
|---|---|---|---|
| `pause` | 13 | 1,145 | matches #2042's own slot-13 baseline |
| `booster_hand` | 14 | 6,535 | the pack dealt **with** a hand; slot 9 is the no-hand variant |
| `won_end` | 15 | 988 | the win panel |
| `lost_end` | 16 | 950 | the loss panel |
| `deck_info` | 17 | **3,686** | reproduces the measurement above exactly |

`deck_info` reproducing this record's own independent 3,686-colour measurement is the
strongest confirmation that the arm is aimed at the right tick.

### Slot 18 is deliberately still not recorded

Its arm is aimed at a tick whose screen is black **by arithmetic**, so a golden there
would be a sha256 over an intended black and could never distinguish a regression
from the design. The rule this record already states — a blank frame with a real
sha256 is the unarmed-slot trap in a better disguise — applies to slot 18 exactly,
so the right answer is to leave it out of `GOLDEN_ALL_SCREENS` rather than to record
it. The arm still compiles; it is verified as build-only. Retargeting it at a tick
that draws is the remaining work, and it is not a capture.

### What each golden declares

Each entry declares `sources`, without which `check-golden-fixtures` cannot attribute
commits-since-anchor to the code that draws the screen and nothing would ever report
it going stale:

- `pause` → `src/screen/pause.c`
- `booster_hand` → `src/screen/booster.c`, `src/screen/shop.c`
- `won_end` / `lost_end` → `src/screen/endgame.c`
- `deck_info` → `src/draw_deck_info.c`

The fixture is clang-format-clean on the repo's pinned clang-format, and
`check_golden_json_style.sh` passes all three of its checks — including the one that
proves clang-format over the writer's own serialisation is byte-identical to the
committed file. That matters here because the record for #1440 is what makes a
capture committable without hand-formatting.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]