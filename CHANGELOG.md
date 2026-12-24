# Changelog

All notable changes to PSPalatro are documented here.

The format is based on [Keep a Changelog](https://keepachangelog.com/),
and this project adheres to [Semantic Versioning](https://semver.org/).

---

## [Unreleased]

### Added
- Root README.md with build instructions, screenshot, and badges
- Community standards: LICENSE (GPLv3), CODE_OF_CONDUCT, SECURITY.md, SUPPORT.md
- Repository topics for discoverability (psp, homebrew, balatro, pspsdk, etc.)
- `make golden-status`: runtime-free preflight that reports stale golden screens
  before a sweep or re-record (#2585)
- `make status-check` / `doc-status.py --check-online`: verify the generated
  STATUS queue blocks against GitHub after closing issues; `PSP_LATRO_REF` lets
  public-sync branches check against the public mainline (#3038, #3043)
- `landing-gate --no-pixels`: explicit handoff path that keeps cold-boot markers
  and CI-state assertions while the committed pixel golden baseline is frozen
  (#2585)
- `make golden-update`: multi-screen refreshes record and verify through the
  one-boot batch capture lane; `--no-batch` keeps the per-screen path (#3041)

### Fixed
- Golden failures keep their evidence: a mismatch now retains the captured frame
  and records the bbox of the pixels that differ (#2586)
- The golden harness printed no mismatch message at all: `set -e` aborted it at the
  comparison, so `GOLDEN MISMATCH` and the could-not-audit distinction were dead
  code (#2586)
- CI pipeline: formatting check, unit tests, PSP build now pass (Issue #519)
- Asset validation: all 51 violations resolved — SVG source moved, check script adjusted (Issue #523)
- Unit test `test_ui_tree` adapted for VBOX layout refactor
- All PPSSPP launch paths now close existing PPSSPP games before launching a new one (shared `scripts/close-ppsspp.sh`); concurrent instances previously collided on the shared Memory Stick (save state, deployed EBOOT, capture paths)
- Background swirl perf: domain-warp iterations 5→3 + hoisted frame-constant rotation trig above the vertex loop (perf profile 2026-08 #1 hotspot, ~24 % of frame) — same vortex/palette/motion, ~40 % fewer VFPU trig ops per vertex

## [v0.14] — 2026-07-27

AI enablers, collection fixes, crash capture.

### Added
- PPSSPP crash capture pipeline for runtime testing
- Automated compile-fix retry loop (`build-with-log.sh`)
- AI enabler verification script (#708)
- Shop sell flow — visual sell prompts for owned jokers/consumables
- Redrawn shop panel textures matching the original Balatro style (4 outlined sub-bays)

### Fixed
- Collection screen: card aspect ratio in grid items, blind chips, editions icons, boss reveal timing, RNG seeding, tile carray loading from `.rodata`, seal coordinates, collection card art
- Texture corruption — 8-pixel block swizzle for all 16-bit textures (matching PSP GE expectation)
- Main menu: button order/layout per spec, focus wrap-around, dangling-pointer crash on return to menu (`g_focused_node` reset), immediate collection build
- Overlay handling: immediate hide on dismiss, baked modal panel skipped when overlay has its own background, focus border for `UI_OBJECT` types
- Settings/options/credits/stats/run_setup: compact panel redesigns and font normalization to the `FONT_ROLE` system
- Debug warp to menu while an overlay is open no longer leaves the overlay visible (#690)

### Changed
- Card atlas textures switched from ABGR4444 to ABGR1555 (memory savings)
- Menu/settings/UI revamp — compact panels, collection, stats, shop performance
- SVG assets regenerated using intrinsic SVG dimensions

## [v0.13] — 2026-07-22

Blind panel rework, baked shop textures, colour fix.

### Added
- Full SVG→PSP texture pipeline: SVG sources baked at build time (Makefile deps, texture handles, loading)
- Baked textures: 3-tier blind panels (small/big/boss), three sidebar variants (blind select, in-game, shop), shop panel with zone separators, rarity badges, CRT overlay, title logo
- Unified background colour system — original Balatro dark green felt, per-stage backgrounds (ingame=felt, shop=amber, blinds=teal)
- Animated backgrounds: spiral galaxy, pixel galaxy, cloud galaxy variants
- Credits/about screen (#308)
- `ui_reserve_children` API (#330)
- Jokers earnings line on cashout panel (#351)

### Fixed
- Shop: draw-loop triple-draw positions (#600), array overflow, stale scoring text in sidebar; sidebar now shows stat values (hands, discards, wallet, ante, round)
- Blind select: cached animated background, batched scanlines, flat UI lookup, merged focus pass
- Scorebox: centered labels, FONT_ROLE_MED fix, reroll button font
- Hands/discards titles and values: alignment, centring, overlap fixes
- Graphics: `.tex` files load from the save data path (`ms0:/PSP/SAVEDATA/PSPALATRO/`), NEAREST filtering for crisp pixel art

### Changed
- Performance: texture-batched rendering, batched hand card draws by 8BitDeck tile, single-pass shadow text (8-direction outline → 2px offset), eliminated dual-pass UI draw, dirty flags + joker hint cache
- Background system: animated background replaced by solid per-stage colors
- Blind panels: absolute positioning of child nodes matching SVG zones when baked texture is loaded

## [v0.12] — 2026-07-16

13 critical blockers fixed. First broadly playable alpha.

### Added
- Core gameplay loop: blinds, hands, discards, scoring with full poker hand detection
- 150 jokers with effects (scoring triggers, independent triggers, end-of-hand)
- Tarot, Planet, Spectral cards with full effect dispatch
- Shop system: buy/sell jokers, consumables, vouchers, booster packs
- Blind selection with 8 antes and increasing difficulty
- Boss blinds with unique mechanics
- Challenges and tags system
- Save/load: run persistence, settings, profiles, high scores
- UI framework: UINode tree with VBOX/HBOX layout, sidebar, focus navigation
- Automated event system for card animations and scoring sequences
- Title screen, main menu, credits screen
- PPSSPP emulator support via `make deploy-ppsspp`

### Fixed
- 13 critical gameplay bugs blocking full playthroughs
- Memory corruption in card rendering pipeline
- Input navigation edge cases in shop and blind select screens
- Score calculation errors with enhancement/edition/seal interactions

### Changed
- Refactored color system: ~150 raw hex values replaced with named constants
- Standardized C code style across all source files
- Unified build system with PSPSDK toolchain

### Known Issues
- Game runs at ~30 FPS (target: 60 FPS) — see Issue #496
- Several visual polish items outstanding (see Issue #463)
- Animation system needs redesign — 10+ ad-hoc approaches (see Issue #436)
- Asset textures need optimization (non-POT, 32-bit depth)
- Wiki and full documentation still in progress

---

## Template for future releases

```
## [v0.13] — YYYY-MM-DD

### Added
- 

### Fixed
- 

### Changed
- 

### Known Issues
- 
```
