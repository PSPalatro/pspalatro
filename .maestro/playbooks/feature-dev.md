# Feature Development

## Role: Gameplay Programmer / Game Designer

Implementing a new PSP-latro feature. The game is a Balatro clone in C for PSP.

## Reference flow

1. Read the Lua equivalent in `Balatro V0.11/game_unpacked/` for behavior reference
2. Check if the feature maps to an existing C pattern (joker, tarot, planet, blind, screen)
3. Implement in `src/`, unity build pattern
4. Wire up UI: screen definitions live in `src/ui/`, draw calls in `draw_core.c`
5. Add any new textures from the Lua assets

## PSP constraints

- 480x272 framebuffer, fixed-function GPU
- Cards are sprite-based, not 3D
- Text uses bitmap fonts, not TTF
- Input: d-pad navigation, X to confirm, O to cancel

## Tasks

- [ ] Read Lua source for reference behavior
- [ ] Design C implementation (data structures, game state hooks, rendering)
- [ ] Implement in `src/` following existing patterns
- [ ] Build: `make clean && make -j$(nproc)`
- [ ] Run tests: `make -C tests/unit run`
- [ ] Test in PPSSPP
