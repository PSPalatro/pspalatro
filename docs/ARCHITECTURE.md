---
type: doc
status: done
area: architecture
tags: [architecture, index]
priority: p0
effort: large
---

# PSPalatro Architecture

**Current** — Build system, the 9 layers, the main loop, state machine, memory layout.
PSPalatro is a fan recreation of Balatro for Sony PSP. Written in C with PSPSDK. Unity build — all `.c` files `#include`d from `src/main.c`. Single compilation unit `main.o`. Headers alongside sources (no separate `include/`). Header stack: `types.h` → `game_types.h` → `global.h` (master include, 38 lines of includes only).

## 1. Build System

```sh
make                        # Build EBOOT.PBP (release)
make TEST_MODE=1            # Build deterministic test binary
make DEBUG=1                # Build with debug printf
make deploy-ppsspp          # Copy EBOOT + runtime files to PSPALATRO PPSSPP dir
make release-gate        # Clean build + unit tests (release guardrail)
make -C tests/unit run      # Run host-side unit tests
```

Unity build: `main.c` includes all sources via `#include "filename.c"`. Only `main.o` compiled. `main.c`: 671 lines (was 206 at time of writing — refreshed #1255).

## 2. Layered Architecture

9 layers, each depends only on layers below:

| Layer | Directory | Purpose |
|-------|-----------|---------|
| 1 | `src/hal/` | Hardware Abstraction Layer — PSPSDK wrappers |
| 2 | `src/` (platform) | Graphics, audio, input, archive, ini, save, asset, particles |
| 3 | `src/` (state) | Game state init/transitions, per-frame update, core gameplay |
| 4 | `src/` (domain) | Cards, joker, boss, shop logic; animation events; event queue |
| 5 | `src/` (render) | Draw dispatch, gameplay rendering, legacy UI rendering |
| 6 | `src/ui/` | UINode tree framework, pool allocator, sidebar builder |
| 7 | `src/screen/` | Per-screen UI builders (menu, shop, ingame, etc.) |
| 8 | `src/input/` | Per-zone input handlers (game, menu, shop, pause) |
| 9 | `tests/unit/` | Host-compiled unit tests (`-DHOST_TEST`) |

## 3. File Layout

```
src/
├── main.c              # Entry point + unity include chain
├── global.h            # Master include (38L, includes only)
├── types.h             # Foundation types (361L)
├── game_types.h        # Game data model (1168L)
├── game_constants.h    # Named constants (14L)
├── game.c              # Core gameplay (859L as of #1255 refresh; was 2444L)
├── game_state.c        # State init/transitions (349L)
├── game_loop.c         # Per-frame update (15L)
├── game_input.c        # Input router (149L)
├── game_util.c         # RNG, card/joker helpers (478L)
├── draw_core.c         # Top-level draw dispatch (643L)
├── draw_gameplay.c     # Card/joker rendering (1023L)
├── draw_ui.c           # Menu/settings/splash rendering (695L)
├── graphics.c          # Textures, fonts, quads, scissor (2014L)
├── audio.c             # OGG + SFX (504L)
├── input.c             # Raw PSP pad reading (30L)
├── input_nav.c         # Nav helpers (96L)
├── particles.c         # Chip + text bursts (152L)
├── lazy_tex.c          # Lazy-load / one-shot init guards (27L)
├── save.c              # Save/load persistence (410L)
├── archive.c           # .love zip reader (108L)
├── ini.c               # Config parser (121L)
├── callbacks.c         # PSP kernel callbacks (30L)
├── entity_event.c      # Animation events (583L)
├── automated_events.c  # Event queue (392L)
├── events_score.c      # Scoring logic
├── events_joker_table.c# Joker effect dispatch table
├── events_actions.c    # Event action implementations
├── util_boss.c         # Boss blind logic (449L)
├── util_cards.c        # Card helpers (311L)
├── util_deck.c         # Deck ops (127L)
├── util_joker.c        # Joker helpers (105L)
├── util_shop.c         # Shop helpers (402L)
├── test_runner.c       # Host test runner (#ifdef TEST_MODE)
│
├── hal/                # Hardware Abstraction Layer (6 files)
│   ├── hal_audio.c     #   (15L)
│   ├── hal_display.c   #   (7L)
│   ├── hal_kernel.c    #   (46L)
│   ├── hal_pad.c       #   (17L)
│   ├── hal_power.c     #   (7L)
│   └── hal_rtc.c       #   (11L)
│
├── ui/                 # UI Tree Framework
│   ├── ui.c            #   UINode framework (1743L)
│   ├── ui_pool.c       #   256-slot static pool (53L)
│   ├── sidebar.c       #   Sidebar builder (515L)
│   ├── ui.h            #   Public API
│   └── sidebar.h       #   Sidebar API
│
├── screen/             # Per-screen builders
│   ├── menu.c          #   (456L)
│   ├── blinds.c        #   (176L)
│   ├── ingame.c        #   (501L)
│   ├── shop.c          #   (1102L)
│   ├── cashout.c       #   (88L)
│   ├── pause.c         #   (94L)
│   ├── endgame.c       #   (112L)
│   ├── booster.c       #   (117L)
│   └── runinfo.c       #   (102L)
│
└── input/              # Per-zone input handlers
    ├── input_game.c    #   (813L)
    ├── input_menu.c    #   (492L)
    ├── input_shop.c    #   (333L)
    └── input_pause.c   #   (49L)
```

## 4. Module Map — Line Counts & Purpose

### Layer 1: HAL (src/hal/)

| File | Lines | Purpose |
|------|-------|---------|
| `hal_audio.c` | 15 | `hal_audio_init()`, `hal_audio_end()` |
| `hal_display.c` | 7 | `hal_display_set_mode()` |
| `hal_kernel.c` | 46 | `hal_kernel_dcache_writeback_all()`, `hal_kernel_exit_game()` |
| `hal_pad.c` | 17 | `hal_pad_read()` |
| `hal_power.c` | 7 | `hal_power_set_clock()` |
| `hal_rtc.c` | 11 | `hal_rtc_tick()` |

### Layer 2: Platform Services

| File | Lines | Purpose |
|------|-------|---------|
| `graphics.c` | 2014 | Texture loading, BMFont, quad drawing, scissor stack, loading screen |
| `audio.c` | 504 | OGG streaming via libvorbis, SFX loading/playback, volume control |
| `input.c` | 30 | Raw PSP pad + analog via `sceCtrlPeekBufferPositive` |
| `input_nav.c` | 96 | Nav direction helpers for focus list |
| `archive.c` | 108 | `.love` zip reader via libzip — `archive_open/close/read` |
| `ini.c` | 121 | INI-style config parser — `ini_parse_file()` |
| `save.c` | 410 | Save/load game state, settings, collection, highscores |
| `particles.c` | 152 | Chip + text burst particle effects |
| `lazy_tex.c` | 27 | Lazy-load / one-shot init guards — `lazy_tex_get()`, `lazy_once()` |
| `callbacks.c` | 30 | PSP kernel callbacks (exit, suspend) |

### Layer 3: Game State & Loop

| File | Lines | Purpose |
|------|-------|---------|
| `game_state.c` | 349 | `game_init_logic()`, `game_restart_game()`, `game_start_run()`, `game_go_to_stage()` |
| `game_loop.c` | 15 | `game_update()` — per-frame: automated events → anim events → input → counter |
| `game.c` | 859 (was 2444 at time of writing — refreshed #1255) | Core gameplay — `game_start_ingame()`, scoring, card ops, shop logic |
| `game_input.c` | 149 | Input router — dispatches to `src/input/*.c` based on `input_focused_zone` |
| `game_util.c` | 478 | RNG, joker/tarot/planet helper accessors, deck ops |

### Layer 4: Domain Logic

| File | Lines | Purpose |
|------|-------|---------|
| `util_cards.c` | 311 | Card effect helpers (enhancement, edition, seal scoring) |
| `util_deck.c` | 127 | Deck initialization and manipulation |
| `util_joker.c` | 105 | Joker effect parameter lookups |
| `util_boss.c` | 449 | Boss blind effect logic |
| `util_shop.c` | 402 | Shop item generation, stock logic |
| `entity_event.c` | 583 | Animation event system |
| `automated_events.c` | 392 | Automated event queue (scoring pipeline) |
| `events_score.c` | — | Scoring calculation |
| `events_joker_table.c` | — | Joker effect dispatch table |
| `events_actions.c` | — | Event action implementations |

### Layer 5: Rendering

| File | Lines | Purpose |
|------|-------|---------|
| `draw_core.c` | 643 | `game_draw()` top-level dispatch, debug overlay, loading screen, animated background |
| `draw_gameplay.c` | 1023 | Card/joker/consumable rendering, rich card drawing (bevels, rank/suit art) |
| `draw_ui.c` | 695 | Legacy menu/settings/splash screen rendering |

### Layer 6: UI Tree

| File | Lines | Purpose |
|------|-------|---------|
| `ui/ui.c` | 1743 | UINode framework — nodes, layout, styling, animation, focus, drawing |
| `ui/ui_pool.c` | 53 | 256-slot static pool allocator — prevents heap fragmentation |
| `ui/sidebar.c` | 515 | Sidebar builder (deck stats, score display) |

### Layer 7: Per-Screen Modules (src/screen/)

| File | Lines | Purpose |
|------|-------|---------|
| `blinds.c` | 176 | Blind selection screen builder |
| `booster.c` | 117 | Booster pack open screen |
| `cashout.c` | 88 | Cashout panel (end-of-round earnings) |
| `endgame.c` | 112 | Win/lose screen |
| `ingame.c` | 501 | Main gameplay HUD (hand area, jokers, consumables, buttons) |
| `menu.c` | 456 | Main menu + run setup + collection + high scores |
| `pause.c` | 94 | Pause overlay |
| `runinfo.c` | 102 | Run info overlay |
| `shop.c` | 1102 | Shop screen (items, boosters, vouchers, reroll) |

Each exports: `void ui_build_X()`, `void ui_update_X()`, and `extern struct UINode *g_X_root`.

### Layer 8: Per-Zone Input (src/input/)

| File | Lines | Purpose |
|------|-------|---------|
| `input_game.c` | 813 | Hand zone, jokers, consumables, sort, play/discard |
| `input_menu.c` | 492 | PLAY, OPTIONS, QUIT, COLLECTION, settings tabs |
| `input_shop.c` | 333 | Singles, boosters, reroll, voucher, next-round |
| `input_pause.c` | 49 | Resume, settings, main menu |

### Layer 9: Tests

| Suite | File | Purpose |
|-------|------|---------|
| test_example | `test_example.c` | Sanity check harness |
| test_game_state | `test_game_state.c` | State init/transitions |
| test_game_util | `test_game_util.c` | RNG, helpers |
| test_ini | `test_ini.c` | Config parser |
| test_input_menu | `test_input_menu.c` | Menu input routing |
| test_layout | `test_layout.c` | UI layout math |
| test_save_load | `test_save_load.c` | Save/load roundtrip |
| test_scoring | `test_scoring.c` | Scoring pipeline |
| test_stubs | `test_stubs.c` | Host stubs (not a suite) |
| test_automated_events | `test_automated_events.c` | Event queue |
| test_ui_tree | `test_ui_tree.c` | UINode tree ops |
| test_ui_widget | `test_ui_widget.c` | Widget rendering |

10 suites (excludes `test_stubs.c` helper and `test_example.c` harness). Host-compiled with `-DHOST_TEST`.

## 5. Main Loop

```
main()
├── setup_callbacks()                ← PSP exit/suspend (callbacks.c)
├── audio_init()                     ← hal_audio + pspaudiolib
├── graphics_init()                  ← GU init, framebuffer
├── ui_pool_init()                   ← 256-slot node pool
├── input_init()                     ← sceCtrl init
├── game_init_draw_load_fonts()      ← BMFont files
├── init_more_stuff()
│   ├── game_init_load_file_values() ← settings.ini → g_settings
│   ├── hal_power_set_clock()        ← 333MHz (if overclock enabled)
│   ├── archive_open()               ← game.love zip
│   ├── game_init_logic()            ← state machine + data tables
│   ├── game_init_draw()             ← load textures (boot handles)
│   ├── audio_load_ogg_from_archive()← start music
│   ├── audio_load_all_sfx()         ← load SFX
│   ├── archive_close()              ← no longer needed
│   └── event_init()                 ← animation system init
└── while (running())
        game_run_frame()
        ├── game_debug_tick_start()
        ├── audio_update()           ← stream OGG (if audio on)
        ├── game_debug_tick_mark(DBG_PHASE_AUDIO)
        ├── input_update()           ← read PSP pad (skip during splash)
        ├── game_debug_tick_mark(DBG_PHASE_INPUT)
        ├── game_update()            ← state-machine tick (game_loop.c)
        │   ├── automated_event_run()
        │   ├── event_run()
        │   └── game_input_update()  ← dispatches to input/*.c
        ├── game_debug_tick_mark(DBG_PHASE_UPDATE)
        ├── game_draw()              ← render current stage
        └── game_debug_tick_mark(DBG_PHASE_DRAW)
```

`main.c` is 206 lines. `init_more_stuff()` does archive_open + game_init_logic + game_init_draw + audio_load_ogg. `game_run_frame()` is the per-frame tick (82-94).

## 6. Game State Machine

Two nested state enums: `stage` (major phase) and `sub_stage` (minor phase within stage). Both defined in `game_types.h`.

### Stages

| Stage | Value | Sub-stages |
|-------|-------|------------|
| `GAME_STAGE_MENU` | 0 | DEFAULT(0), SETTINGS(1), RUN_SETUP(2), TRANSITION_TO_BLINDS(4), COLLECTION(6), COLLECTION_LIST(7), COLLECTION_DETAIL(8), HIGH_SCORES(9), SPLASH(13) |
| `GAME_STAGE_BLINDS` | 1 | DEFAULT(0) |
| `GAME_STAGE_INGAME` | 2 | PICK_HAND(0), WON(1), WON_END(2), LOST_END(3) |
| `GAME_STAGE_SHOP` | 3 | MAIN(0), BOOSTER_HAND(1), BOOSTER_NO_HAND(2) |

Overlay sub-stages (cross-stage): DECK_INFO(10), RUN_INFO(11), PAUSE_OVERLAY(12).

### Transitions

```
MENU ──(New Run)──→ BLINDS ──(Select)──→ INGAME ──(Win)──→ SHOP ──(Next Round)──→ BLINDS
                                                      ──(Lose)──→ MENU
```

State transitions handled by `game_go_to_stage()` in `game_state.c` (266-349). Saves previous stage/sub_stage for back navigation. Calls `game_start_ingame()` on `INGAME/PICK_HAND`, `game_go_to_next_blind()` on `BLINDS` entrance, `game_start_shop()` on `SHOP/MAIN`.

`game_init_logic()` (28-173 in game_state.c) initializes all 15 sub-structs of `g_game_state`, poker hand level table, full deck, joker slots, consumables, shop defaults, stats, discoveries, and sets initial `MENU/DEFAULT` stage.

### Poker Hands

`GAME_POKER_HAND_NONE`(0), `HIGH_CARD`(1), `PAIR`(2), `TWO_PAIR`(3), `THREE_OF_A_KIND`(4), `STRAIGHT`(5), `FLUSH`(6), `FULL_HOUSE`(7), `FOUR_OF_A_KIND`(8), `STRAIGHT_FLUSH`(9), `FIVE_OF_A_KIND`(10), `FLUSH_HOUSE`(11), `FLUSH_FIVE`(12). 13 hand types.

## 7. Game State — g_game_state

Singleton `struct GameState g_game_state` in `game_state.c`. Composed of 15 extracted sub-structs:

| Sub-struct | Field | Purpose |
|-----------|-------|---------|
| `StageState` | `.stage_state` | Stage + sub_stage + previous navigation |
| `InputState` | `.input_state` | Focus zone + cross_pressed |
| `RunState` | `.run` | Ante, blind, round, totals |
| `BossState` | `.boss` | Boss blind debuffs, per-boss flags |
| `ScoringState` | `.scoring` | Score, hands/discards remaining, current hand |
| `EconomyState` | `.economy` | Wealth, joker/consumable slots |
| `PokerHandTable` | `.poker_hands` | Per-hand base chips/mult/level |
| `Modifiers` | `.modifiers` | Stake effects (no blind reward, no interest, etc.) |
| `Collection` | `.collection` | Collection overlay nav |
| `DiscoveriesState` | `.discoveries` | Per-type discovery bitfields |
| `CashoutState` | `.cashout` | Cashout panel values |
| `ShopState` | `.shop` | Shop inventory, reroll, voucher |
| `ScoreNumberState` | `.score_number` | Floating score popup |
| `HandScoreDisplay` | `.hand_score_display` | Hand score panel animation |
| `MiscFlags` | `.misc` | Show highlighted, moving_card, etc. |

Plus inline: `struct Jokers`, `struct Consumables`, `struct Cards`, `struct CardReferences` (hand, played_hand, full_deck, current_deck), `deck_info`, `stats`.

## 8. Input System

27 `INPUT_FOCUSED_ZONE_*` constants (enum `InputFocusedZone`, values 0-26). Defined in `game_types.h` (707-736).

`game_input_update()` in `game_input.c` (149L) routes button events to per-zone handlers in `src/input/*.c`:

| Zone Range | Handler File | Covers |
|-----------|-------------|--------|
| HAND(1), JOKERS(2), CONSUMABLES(3), SORT_HAND_RANK(11), SORT_HAND_SUIT(12), HAND_PLAY(13), HAND_DISCARD(14), DECK(19), DECK_INFO_CLOSE(20), DECK_INFO_CARD(21) | `input_game.c` | 813L — gameplay interaction |
| SHOP_SINGLES(4), SHOP_BOOSTERS(5), SHOP_NEXT_ROUND(6), SHOP_REROLL(7), SHOP_VOUCHER(8), BOOSTER_ITEMS(15) | `input_shop.c` | 333L — shop transactions |
| MENU(18), RUN_SETUP(24), MENU_NEW_RUN(26), COLLECTION overlays | `input_menu.c` | 492L — menu navigation |
| PAUSE_OVERLAY(12), RESUME, SETTINGS | `input_pause.c` | 49L — pause overlay |

D-pad/analog: scroll between zones via `input_nav.c` helpers. Cross: confirm, Circle: cancel/back.

`struct Settings g_settings` in `types.h` (81-105) — 21 fields: archive filename, hand size, hands, discards, wealth, joker/consumable/shop slots, audio/move/overclock toggles, ante scaling, speed, volume, debug, shake, CRT, settings tab.

## 9. UI Tree System

Framework in `src/ui/ui.c` (1743L). Nodes stored in `src/ui/ui_pool.c` (53L) — fixed-size pool of 256 `UINode` slots. Pool prevents heap fragmentation across stage transitions.

### Architecture

- `UINode` is base widget type (position, size, children, style, focusable flag)
- Widget types: `UI_TEXT`, `UI_IMAGE`, `UI_PANEL`, `UI_CONTAINER`, `UI_BUTTON`, etc.
- `ui_create(type, ...)` allocates from pool, returns `struct UINode *`
- `ui_destroy(node)` frees back to pool
- `ui_layout(node)` computes positions (layout pass)
- `ui_draw(node)` renders node tree (draw pass)

### Auto-Discovery Focus

`g_focus_list` (capacity `MAX_FOCUS_BUTTONS=64`) is rebuilt each frame by traversing all nodes with `focusable=true`. Input system uses this list for zone navigation.

### Builder Pattern

Per-screen modules in `src/screen/` use builder pattern:
- `ui_build_X()` — creates node tree (called on stage entrance)
- `ui_update_X()` — updates node data (called each frame)
- `extern struct UINode *g_X_root` — root node for the screen

Screen builders: menu, blinds, ingame, shop, cashout, pause, endgame, booster, runinfo.

### Sidebar

`src/ui/sidebar.c` (515L) builds the persistent left sidebar: deck count, score display, ante/blind info. Shared across ingame and shop stages.

### Migration Status

All major screens migrated to tree. Legacy direct-draw remains for:
- Card rendering (rich textures, bevels, rank/suit art inside `UI_IMAGE` nodes)
- `game_draw_deck_info()` — deck info popup (not tree)
- `game_draw_score_number()` — floating score popups (overlays both paths)
- `game_draw_animated_background()` — background layer (rendered before tree)

## 10. Save/Load

### SaveData Struct

```c
#define SAVE_MAGIC   0x5053504C  // "PSPL"
#define SAVE_VERSION 22
```

`struct SaveData` (game_types.h) — binary format. Every version bump since v13 is an APPEND at
the end of the struct, and `save_struct_size()` (src/save.c) carries one boundary per version so
an older file is read at its own length — v15 (#2751) added the three per-blind states there,
v16 (#2793) appends the checkpoint stage/substage + shop snapshot, v17 (#2927) appends
the run-start deck size (Erosion) and consumable editions (Perkeo Negative copies), v18
(#2929) appends the live used-card masks, run-global Tarot-use total and last-used card,
v19 (#2930) appends the run-global unique-planet mask (`run_planets_used`), v20 (#2931)
appends the cumulative Ectoplasm hand-size penalty counter (`ecto_minus`), v21 (#2933)
appends the boss-use counters (`boss_uses[]`) and Pillar per-card ante flags
(`card_played_ante_bits[]`), and v22 (#2960) appends the Handy/Garbage run tag counters
(`run_hands_played_total`, `run_unused_discards`) and the Voucher Tag second voucher
(`voucher_type2`, `voucher_available2`). Profile files are
append-only too: profile format v8 (#2932) appends voucher unlock career counters, minimum hand
size and the unlocked-plus bitmask after the v7 deck/stake win matrix (v7 saves zero-fill the
new block). Magic + version header, then run state (ante, blind, round), economy, totals, hand_size, poker hand table, boss state, discoveries (v5), deck/stake selection, modifiers (v5), stats (v6 — cards_played, cards_discarded, max_score, cards_purchased, times_rerolled), flush/five flags (v6).

### PSP Path

```
ms0:/PSP/SAVEDATA/PSPALATRO/
```

Empty string for `HOST_TEST` so unit tests write to cwd.

### Scope

| Operation | Function | File |
|-----------|----------|------|
| Run save | `game_save_run()` | `save.c:19` |
| Run load | `game_load_run()` | `save.c` |
| Delete save | `game_delete_save()` | `save.c` |
| Has save | `game_has_save_data()` | `save.c` |
| Settings save/load | `game_save_settings()` / `game_load_settings()` | `save.c` |
| Collection save/load | `game_save_collection()` / `game_load_collection()` | `save.c` |
| High scores save/load | `game_save_high_scores()` / `game_load_high_scores()` | `save.c` |
| High scores update | `game_update_high_scores()` | `save.c` |

## 11. Asset Pipeline

Textures reach the GE by one of three routes. None of them is a name-keyed
runtime cache — there is no `asset_load()` on a live path (#1330 removed the
declared-but-never-wired refcounted layer, and the `tex_get()` it was vaguely
paired with never existed):

- **Baked carrays** — build-time bakers emit PNG data as C arrays linked into
  the ELF (`.rodata`; ~8.5 MB measured for #1329). Never freed.
- **Runtime PNGs** — decoded on demand through `graphics_load_texture*()`
  (archive or filesystem), swizzled for the GE.
- **Procedurals** — `graphics_procedural.c` generates vignette/tile/panel/
  bevel/rounded-rect/missing textures at boot.

Names resolve through the generated manifest (`build/generated/tex_manifest.h`)
and `graphics_load_texture_by_key()`.

### Residency

Textures live in **main RAM**, not VRAM — `sceGuTexImage()` is handed the
pointer and the GE samples it over the bus. That is arithmetic, not preference:
VRAM is 2,097,152 B and the three 512x272x4 framebuffers take 1,671,168 B,
leaving 425,984 B, far short of the texture set. Slot accounting (96 slots) is
in `src/texture_stats.c`; see #1329.

### Load-once guards

A texture decoded on first use is guarded by `src/lazy_tex.c`: `lazy_tex_get()`
(handle, attempted, failure cached) or `lazy_once()` (multi-texture
initialisers). This replaced the per-site `-2 = uninit` / int-flag idioms that
had accumulated across the draw and UI code (#1330).

## 12. Animation Events

`src/entity_event.c` (583L). Events queued and processed each frame by `event_run()` (called from `game_update()`).

### 7 Event Types

| Event | Purpose |
|-------|---------|
| `EVENT_MOVE_CARD` | Animate card from one position to another |
| `EVENT_ARRANGE_CARDS` | Rearrange cards in a row |
| `EVENT_POP_UP_CARD` | Pop a card up (selection highlight) |
| `EVENT_SHOW_NUMBER` | Floating score number (chips, mult, money) |
| `EVENT_SHAKE` | Screen shake or item shake |
| `EVENT_INTERPOLATE_VALUE` | Smoothly interpolate a float over time |
| `EVENT_POP` | Scale-pop animation for items |

### 6 Card Locations

`EVENT_CARD_LOCATION_HAND`, `PLAYED`, `JOKER`, `CONSUMABLES`, `SHOP_SINGLES`, `BOOTER_ITEMS`

## 13. Automated Event Queue

`src/automated_events.c` (392L). Scoring/discard/draw pipeline processed by `automated_event_run()` each frame.

### 20 Event Types

```
AUTOMATED_EVENT_SCORE               → scoring calculation + joker triggers
AUTOMATED_EVENT_DISCARD              → discard selected cards
AUTOMATED_EVENT_HAND_CARD_SWAP       → animation: cards to played area
AUTOMATED_EVENT_DRAW                 → draw cards from deck
AUTOMATED_EVENT_CASH_OUT             → end-of-round earnings
AUTOMATED_EVENT_SORT_HAND            → sort hand by rank/suit
AUTOMATED_EVENT_BUY/SELL_JOKER       → shop transactions
AUTOMATED_EVENT_BUY/SELL_CONSUMABLE  → consumable transactions
AUTOMATED_EVENT_USE_PLANET           → planet card upgrade
AUTOMATED_EVENT_USE_TAROT            → tarot card effect
AUTOMATED_EVENT_ADD_SCORE            → increment score display
AUTOMATED_EVENT_WAIT                 → pause (timing)
AUTOMATED_EVENT_SELECT_BLIND         → blind selection transition
AUTOMATED_EVENT_OPEN_BOOSTER         → open booster pack
AUTOMATED_EVENT_ADD_BOOSTER_CARD     → add card from booster
```

## 14. PSP Constraints

| Constraint | Value |
|-----------|-------|
| Screen resolution | 480x272 (framebuffer: 512x272) |
| User RAM | ~24 MB (after kernel + buffers) |
| CPU clock | 333 MHz (default 222, overclocked to 333) |
| GPU | Fixed-function GU via `pspgu`/`pspgum` |
| Display lists | 64KB vertex buffer, GU_COMMANDS direct mode |
| Textures | Swizzled, power-of-2, ABGR32 / CLUT4/8 |
| Audio | OGG Vorbis streaming via `pspaudiolib` + SFX |
| Storage path | `ms0:/PSP/SAVEDATA/PSPALATRO/` |
| Thread model | Single-threaded (main thread only) |

## 15. Testing

11 host-side test suites in `tests/unit/`. Each is a standalone C file compiled with `-DHOST_TEST` against a stub environment (`test_stubs.c`).

### Test Commands

```
make -C tests/unit           # Build all test binaries
make -C tests/unit run       # Run all test suites
make release-gate         # Full build + test pipeline
```

### Suites

| Suite | Tests |
|-------|-------|
| test_automated_events | Event queue scheduling and processing |
| test_game_state | Game state initialization and transitions |
| test_game_util | RNG, utility helpers |
| test_ini | Config parser correctness |
| test_input_menu | Menu input routing |
| test_layout | UI layout math |
| test_save_load | Save/load roundtrip integrity |
| test_scoring | Scoring pipeline calculation |
| test_ui_tree | Tree construction, destruction, hierarchy |
| test_ui_widget | Individual widget rendering stubs |

## 16. Game-Phase Transition Machine

Coroutines drive all stage transitions. Three rules keep the machine consistent.

### Rule 1 — terminal events for stage changes

`game_go_to_stage()` mutates global stage/substage mid-coroutine. Calling it from a non-terminal coroutine stage corrupts state — the coroutine resumes with new stage but its `stage` field is stale.

Fix: stage-changing calls happen in **terminal events** that do one transition and end. Two terminal events exist:

| Event | Transition | Caller |
|-------|-----------|--------|
| `AUTOMATED_EVENT_GOTO_LOST_END` | `INGAME` → `INGAME/LOST_END` | `events_score.c` END_ROUND (lose branch) |
| `AUTOMATED_EVENT_GOTO_WON_END` | `INGAME` → `INGAME/WON_END` (ante-8 boss) | `events_score.c` END_ROUND (ante-8 win) |

Score event END_ROUND uses `AUTO_EVENT_EXIT_AND_CALL(terminal_event)` — pops score, pushes terminal. Terminal sets `cash_out_done`, calls `game_delete_save()`, transitions, ends.

Non-ante-8 WIN keeps using `AUTOMATED_EVENT_CASH_OUT` coroutine. Cash-out sets `INGAME/WON` substage in its first stage, runs calculations, blocks on `WAIT_CONFIRM` for user input, then transitions to `SHOP/MAIN` in END_ROUND.

### Rule 2 — pause-back through `game_go_to_stage()`

`game_go_to_stage()` saves `previous_stage` / `previous_sub_stage` / `previous_input_focused_zone` before writing new values. Pause entry and pause-exit both route through it:

| File | What |
|------|------|
| `src/game_input.c:42` | Pause entry: `game_go_to_stage(stage, PAUSE_OVERLAY)` |
| `src/input/input_pause.c:25` | Continue: `game_go_to_stage(previous_stage, previous_sub_stage)` |
| `src/input/input_pause.c:30` | Main Menu: `game_go_to_stage(MENU, MENU_DEFAULT)` + `ui_hide_overlay()` |

Direct `sub_stage =` writes from input handlers are forbidden.

### Rule 3 — UI tree lifecycle on stage change

Root UI trees (`g_menu_root`, `g_blind_root`, `g_run_root`, `g_shop_root`) are destroyed when leaving their top-level stage. Without this, the 256-node pool exhausts after 2-3 screens → null-pointer crash.

`game_go_to_stage()` destroys the old stage's root when `new_stage != old_stage`. Sub-stage transitions (e.g. `INGAME/PICK_HAND` → `INGAME/WON`) keep the tree. Overlay trees (pause, runinfo, cashout, endgame, booster) share the underlying stage tree and are not destroyed on overlay entry/exit.

### INGAME sub-stage matrix

| Sub-stage | Set by | Draw | Purpose |
|-----------|--------|------|---------|
| `PICK_HAND` (0) | `game_start_ingame()` | `game_draw_ingame_hand()` + HUD tree | Main gameplay |
| `WON` (1) | `automated_event_cash_out` first stage | `game_draw_cash_out_panel()` | Cash-out summary |
| `WON_END` (2) | `AUTOMATED_EVENT_GOTO_WON_END` | `game_draw_you_win_panel()` | Final win (ante-8) |
| `LOST_END` (3) | `AUTOMATED_EVENT_GOTO_LOST_END` | `game_draw_game_over_panel()` | Game over |

`WON` was previously unreachable (no caller set it). Cash-out coroutine must set it explicitly in its first stage.

### Cash-out input gate

`automated_event_cash_out` has a `WAIT_CONFIRM` stage that blocks on `input_was_button_pressed(INPUT_BUTTON_CROSS)`. Located after the joker loop and before END_ROUND. Both paths to END_ROUND (joker loop fall-through + explicit counter check) must route through WAIT_CONFIRM, not END_ROUND directly.

## 17. Asset Loading — Single Source of Truth

**Rule: each asset type has one canonical origin. Other paths are dead code or explicit fallback only.**

> **Verified 2026-09-10** against `assets/manifest.json` (36 entries — 32 `carray`, 4 `runtime_png`;
> the 14 unreachable sprite-POC carrays were deleted in #1327 and `make check-reachability` now fails
> a baked entry no source can name),
> `Makefile:248-261` and `src/graphics.c:218-259`. The pipeline itself is documented once, in
> [`docs/ASSETS.md`](ASSETS.md) (with its directory map); the table below is the load-path index.
> Same pass: `atlas_init` and `atlas_set_region` no longer exist anywhere in `src/` (`ATLAS_TEX_*`
> survives only in comments in `draw_core.c`), so where this section named them the loader column
> now names the entry point that is actually there.

### Origins (ranked by frequency)

| # | Origin | Loader | Use case |
|---|---|---|---|
| 1 | **Compiled-in carrays** (`build/generated/tex_*.c`, generated from the manifest — 32 carray entries) | `graphics_load_texture_by_key(load_key)` (`src/graphics.c:966`) | pre-swizzled 16-bit `.rodata`, no runtime decode: sidebar/UI art and all 16 atlas tiles |
| 2 | **Filesystem** — the working directory first, then the one asset root: the game directory next to `EBOOT.PBP` (`ms0:/PSP/GAME/PSPalatro/<name>.png`). Root stated once in `src/asset_root.h` | `fopen` + `stbi_load` via `graphics_load_image` | fonts, `role=runtime_png` textures (e.g. `ShopSignAnimation`), shop PNGs, anim_frames |
| 3 | **Archive** (`Balatro.exe` / `game.love` zip) | `archive_load_file_entry` → `zip_fopen` | logos, background, gamepad_ui, tags, stickers, all audio |
| 4 | **Save dir** (`ms0:/PSP/SAVEDATA/PSPALATRO/`) | `save.c` direct I/O | save.dat, highscores.dat, collection.dat, settings.ini |
| 5 | **Embedded** (compiled C arrays) | `#include "font_legacy_data.c"` | legacy 8x8 font bitmaps (fallback only) |

> Origins 2 and 4 are **different directories by construction** (#1331, 2026-09-10): assets deploy
> into the game directory next to `EBOOT.PBP` (`Makefile` `ASSETS_DST` → `PSP_GAME_DIR`), while save
> data stays in `ms0:/PSP/SAVEDATA/PSPALATRO/` (`src/save.h`). `make deploy-ppsspp` also purges asset
> PNGs that a pre-#1331 build left in the save directory — it never touches save files.
>
> **One root, stated once:** `src/asset_root.h`. The Makefile compiles in the same directory it
> deploys to (`-DASSET_ROOT=…` built from `PSP_BASE`), so the loader cannot disagree with the
> deploy. A file that resolves in neither location is reported by name (`asset_miss` in
> `debug.log`) instead of being absorbed by the old five-path probe ladder.

### Per-asset SSOT

| Asset type | SSOT origin | Loader entry | Notes |
|---|---|---|---|
| **Cards** (face, enhancement, edition) | Atlas (carray) | `game_draw_card` (`src/draw_gameplay.c:212`) via `draw_card` (`src/card_render.c:233`) | Single backend; the procedural path was removed (#2284) |
| **Jokers, tarots, planets, spectrals, boosters, vouchers, chips** | Atlas (carray) | `graphics_load_texture_by_key(<load_key>)` — tiles resolved in `draw_gameplay.c:669` | |
| **Sidebar bg + panels** | C arrays + deployed PNGs | `sidebar_paint_art` (the sidebar root's paint hook) reads `g_shop_tex[TEX_SIDEBAR_*]`, bound by `draw_screen_chrome()`; source art is `assets/generated/ui/sidebar/*.png` (loaded by key, `draw_core.c:455`) | PLAIN variant has empty overlay table (procedural only); SHOP variant loads PNGs. Painted from the host tree at the sidebar's layer (#2467) |
| **Shop backgrounds** | Filesystem PNGs | `draw_gameplay.c:620` `g_shop_bg_tex_names[]` | |
| **Fonts** | Filesystem BMFont | `graphics_load_bmfont_from_file(fnt, png)` via `g_font_config[]` | Fallback chain in `game_init_draw_load_fonts`: BODY→SMALL, TITLE→LARGE, LARGE→`graphics_load_big_font` (8x8) |
| **Logos** (balatro, localthunk, playstack) | Archive | `graphics_load_texture_from_archive_16bit` | Menu/credits only |
| **Backgrounds** (background.jpg) | Archive | `graphics_load_texture_scaled_from_archive` | |
| **Gamepad icons** | Archive | `graphics_load_texture_scaled_from_archive("gamepad_ui.png")` | |
| **Tags, stickers, icons** | Archive | `graphics_load_texture_from_archive_16bit` | |
| **Audio (OGG music, SFX)** | Archive | `archive_load_file_entry` | |
| **Save data** | Save dir | `save.c` `fopen` with `SAVE_PATH` | |
| **Settings** | Save dir (host) / filesystem (PSP) | `ini.c` | `ms0:/PSP/SAVEDATA/PSPALATRO/settings.ini` on PSP |

### Card render dispatcher (SSOT)

| Renderer | File | When used |
|---|---|---|
| `draw_card(card)` | `src/card_render.c:59` | **Canonical** — wraps `game_draw_card` + `card_draw_overlays`. Use everywhere a real card face is needed. |
| `game_draw_card(card, override)` | `src/draw_gameplay.c:212` | Atlas path. Direct calls for legacy compatibility (override param). |

**Hand cards = legacy fan in `src/screen/ingame.c:243-346` only.** It calls `draw_card`. Do not add a second hand renderer in `ui_game.c` — this caused double-render with one procedural and one atlas path (bug fixed bc3d4c3, after stash-merge a68820e re-introduced it).

### Font scale convention

`ui_label(text, color, size)` — `size` is a **multiplier on font native size**:
- `1.0` = native pixel dimensions
- `<1.0` shrinks (strokes thin out, becomes unreadable below 0.5 on 6x11)
- `>1.0` enlarges (causes aliasing on 1-bit fonts)

| Font role | Native | Recommended sidebar scales |
|---|---|---|
| `FONT_ROLE_BODY` (6x11) | 6×11 | 1.0 (titles). Below 0.8 unreadable. |
| `FONT_ROLE_SMALL` | 6×11 | legacy alias for BODY |
| `FONT_ROLE_LARGE` (22px) | ~16×15 (m6x11 upscaled) | 0.7–1.0 (values). Below 0.5 strokes disappear. |
| `FONT_ROLE_TITLE` (33px) | 33px | 0.5–1.0 (screen titles) |

`size` is a multiplier, not pixels. Caller picks scale per font native size, not absolute pixel target.

### Dead code to delete (future cleanup)

- `graphics_load_texture_from_archive(tex_archive_path)` legacy font path in `graphics.c:192`
- `font_legacy_data.c` embedded bitmaps (keep only as comment, compile guarded by `#ifdef FONT_LEGACY_FALLBACK`)
- `graphics_load_image_from_archive` callers in `draw_core.c:241-296` are correct (logos use archive) — keep



## See Also

- [[docs/architecture/game-systems|Game Systems]]
- [[docs/architecture/c-api-reference|C API Reference]]
- [[docs/architecture/data-structures|Data Structures]]
