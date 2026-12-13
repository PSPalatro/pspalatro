# Release Preparation

## Role: Release Manager / QA

Verify PSP-latro is ready for a release build. Run these in order.

## Tasks

- [ ] Clean build: `make clean && make -j$(nproc)`
- [ ] Unit tests pass: `make -C tests/unit run`
- [ ] Test in PPSSPP — full gameplay loop (blind → shop → blind)
- [ ] Profile FPS — target 30fps minimum in-game
- [ ] Check memory: `psp-memory` usage under 28MB (leave headroom)
- [ ] Verify assets load (cards, UI, backgrounds, sounds)
- [ ] Check save/load round-trip
- [ ] Tag release, build EBOOT.PBP
