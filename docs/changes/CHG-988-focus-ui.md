---
type: change
status: archived
area: ui
tags: [chg, focus,ui]
created: |
---

# CHG-988-focus-ui

| Field | Value |
|-------|-------|
| Created | 2026-08-15 |
| Last updated | 2026-08-15 |
| Owner | <agent> |
## Context

P1.1 feel item (docs/animation-requirements.md §2.2): the focused consumable
got the +5% hover zoom but not the reference focus treatment. The `focused_ui`
white frame and the USE/SELL button affordances existed only in the disabled
legacy `game_draw_consumables()` (both ingame and shop draw paths moved to the
tree-based rails). Focused consumables in the ingame rail and shop owned-row
showed no frame, no buttons, and (ingame) no hint.

## Approach

Added `game_draw_focused_consumable()` in draw_gameplay.c — one shared helper
drawing the §2.2 treatment: white `focused_ui` frame + USE (R-trigger, red) and
SELL (L-trigger, green, with price) buttons + ability hint. Anchored at the
RAIL SLOT position (x, y), not `draw.x/y` (the legacy arrange target is ~40px
off the tree slot — verified by host layout probe: ingame slots at 416/454 vs
DRAW_CONSUMABLES_X 412/442; shop slots at 354/394 vs 412/442).

- Ingame rail (`game_draw_item_cards`): call the helper when the consumable
  zone is focused.
- Shop owned-row: call the helper (replaces the mis-anchored hint at the legacy
  DrawObject position + the plain "Triangle: Sell $N" text prompt).
- Buttons hang to the LEFT of the card: the consumable rail hugs the right
  screen edge, so the reference's right-attach would clip off-screen.
- reduced_motion: the treatment is static by construction — frame/buttons/hint
  are non-animated draws and the focus-enter juice is gated inside
  `event_add_juice`, matching the reference's "gates animated input, not state".

## Tasks

- [x] Add `game_draw_focused_consumable()` helper (§2.2 frame + buttons + hint)
- [x] Wire into ingame consumable rail focus
- [x] Wire into shop owned-consumable row focus
- [x] Unit-test smoke: all consumable types + reduced_motion path
- [x] `make test` green

## Verification

- [ ] Build passes (`make clean && make`) — PSP toolchain not available in this
      environment; host syntax check of all edited files passes (0 errors),
      draw_gameplay.c compiled + ran under test_draw_gameplay
- [x] Tests pass (`make test`)
- [ ] Visual verification (if UI change) — see notes

## Context sync

- [x] No — change is internal, no context update needed

## Notes

PSP toolchain (psp-config / psp-gcc) is not installed on this machine, so the
full PSP build (`make dev`, `make -j8`) and the in-emulator visual pass could
not be run here; `make test` (host unit tests) is green and all edited C files
pass `gcc -fsyntax-only`. Visual verification on PPSSPP is recommended before
merge.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
