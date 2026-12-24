# PSPalatro

**Balatro's game loop, reimplemented in C for the Sony PlayStation Portable.**

> **Content-complete, release-incomplete.** All 150 jokers, 22 tarots, 12 planets,
> 18 spectrals, 32 vouchers and 28 boss blinds are in (the tree defines 33 boss types —
> the reference's 28 plus five custom ante-8 bosses), the run loop closes, and the
> host suite passes with no failures. What is missing is release work, not content.

Not a wrapper and not an emulator: the Lua game logic rewritten natively against
PSPSDK, for a handheld with 24 MB of RAM, a 333 MHz CPU and no shader stage at
all — content-complete, release-incomplete, and no hardware pass yet.

[![Target: PSP](https://img.shields.io/badge/target-PSP-9013fe)](https://pspdev.github.io/pspsdk/)

*No CI badge yet: the workflow in `.github/workflows/ci.yml` exists but has not been
switched on for this repository (#2610), so a badge would be decoration. The gates that
exist run locally — `make edit-gate` after an edit, and `make landing-gate` on handoff
(`LANDING_GATE_ARGS=--no-pixels` is an explicit skip when no emulator runtime is available).*

---

## One frame, start to finish

Everything the PSP does sixty times a second, in order. The right column is the
file that owns it.

```text
game_run_frame()                                       src/main.c
│
├─ audio_update()          stream OGG, mix SFX         src/audio.c
├─ input_update()          pad → focus zones           src/input.c
├─ game_update()                                       src/game_loop.c
│   ├─ automated_event_run()   scoring / draw / shop coroutines   src/automated_events.c
│   ├─ event_run()             move · shake · pop · interpolate   src/entity_event.c
│   └─ game_input_update()     route to the zone's handler        src/game_input.c
└─ game_draw()                                         src/draw_core.c
    ├─ 1  stage background   18×11 vortex grid, or flat fill
    ├─ 2  stage UI           MENU · BLINDS · INGAME · SHOP   ← src/screen/*.c
    ├─ 3  overlays           deck info · run info · pause
    ├─ 4  particles          chips and floating numbers
    ├─ 5  vignette
    ├─ 6  CRT scanlines      optional, a settings toggle
    └─ 7  sub-stage fade
```

One owner per band: no band draws a band it does not own, and the sidebar's art has
exactly one paint hook. That rule is written down because breaking it is invisible —
the shop sign was drawn twice a frame by two call sites, and nothing failed
([docs/render-ownership.md](docs/render-ownership.md)).

Screens are a state machine; the map below is the screen flow, readable in any terminal or editor —
no renderer involved — and the tree under each screen is built on entry and
destroyed on exit (the node pool holds 384):

```text
MENU    --new run--------> BLINDS
BLINDS  --select---------> INGAME
INGAME  --blind beaten---> SHOP
SHOP    --next round-----> BLINDS
INGAME  --run lost-------> MENU
INGAME  --ante 8 cleared-> YOU WIN
YOU WIN --confirm--------> MENU
```

---

## Numbers we can defend

| | | Where it comes from |
|---|---|---|
| Screen | 480×272, drawn into a 512×272 framebuffer | `docs/ARCHITECTURE.md` §14 |
| Frame budget | 16.67 ms at 60 Hz | `python3 -c 'print(round(1000/60, 2))'` |
| VRAM | 2,097,152 B total — 1,671,168 B is three framebuffers, leaving 425,984 B | `python3 -c 'print(512*272*4*3, 2*1024*1024 - 512*272*4*3)'` |
| Idle headroom | ~7 ms of the 16.7 ms budget unused at menu/ingame idle | `docs/archive/performance_profile_2026-08.md:87` (PPSSPP, 2026-08) |
| C in `src/` | 51,814 lines across 117 `.c` files, plus 8,277 of headers | `find src -name '*.c' -exec cat {} + \| wc -l` and `find src -name '*.c' \| wc -l` |
| Host tests | the suite passes, exit 0 | `make -C tests/unit run` |
| Build | the commit count, not a release number — run the command, do not copy a figure | `git rev-list --count HEAD` |
| Content | 150/150 jokers · 22/22 tarots · 12/12 planets · 18/18 spectrals · 32/32 vouchers · 28/28 reference boss blinds (33 boss types in the tree) | `docs/STATUS.md` |

**Every number above is from PPSSPP or the host.** Nobody has run this on a real PSP
yet — that pass is open as #1063, and it is the only instrument that can answer
whether the motion feels right. Stated here because a landing page that implies
hardware evidence it does not have is worse than one that shows nothing.

---

## Build it with your own copy

The repository ships no Balatro art, audio or Lua. You bring the archive; the build
derives the twenty files it needs from it.

```sh
# 1. Derive the 20 art files (16 atlas tiles + 4 textures) from your own archive.
#    Default is "Balatro V0.11/game.love"; override with the variable.
make assets-from-game LOVE_ARCHIVE=/path/to/game.love

# 2. Build the PSP binary, then run it.
make EBOOT.PBP
make deploy-ppsspp

# 3. Optional, and worth it: prove the derivation matches what we recorded.
make check-assets-reproducible LOVE_ARCHIVE=/path/to/game.love
```

`make assets-from-game` is explicit on purpose — there is no silent auto-derive.
If you skip it, `EBOOT.PBP`, `deploy-*` and `generate-assets` stop and name the step
you missed, rather than failing somewhere deeper. `check-assets-reproducible`
prints `SKIP` (not `PASS`) when there is no archive to derive from: absence is not
evidence.

Host tests need step 1's output but not the archive itself — the texture bake
emits `build/generated/tex_geometry.h`, which most suites include:

```sh
make -C tests/unit run        # after make assets-from-game, once
```

---

## What is not here, and why

**No Balatro assets and no `game.love`** — the art, audio and Lua are LocalThunk's
and Playstack's, not ours to publish; this project was taken down once for
including them, and [CONTRIBUTING.md](CONTRIBUTING.md#copyrighted-assets) is the
standing rule that keeps it from happening again. [PROVENANCE.md](PROVENANCE.md)
records what is in the tree, item by item.

No gameplay screenshots either: `docs/images/` was removed with the art it showed.
What the port looks like is the frame diagram above, which is the thing that stays
true when the art is not in the tree.

---

## Read next

- [docs/STATUS.md](docs/STATUS.md) — where the port stands, and what is honestly missing
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — the nine layers, the state machine, memory layout
- [docs/feature-parity.md](docs/feature-parity.md) — feature by feature, with the deviations named
- [docs/README.md](docs/README.md) — the documentation map
- [CONTRIBUTING.md](CONTRIBUTING.md) — gates, conventions, and the assets policy

## Authors and credits

**PSP port:** Shawes ([@scotthawes](https://github.com/scotthawes)) — the current C
tree, its tests, tools and documentation.

**Original PSP port:** the project began in September 2025 as a limited Lua-driven
implementation of Balatro for the PSP, founded by **InternalRegister**, with the
autumn 2025 work by **Wheeler** ([@GreenNinja2525](https://github.com/GreenNinja2525)).
That first port is the reason this one exists; the current tree is a rewrite, not
their code, so the credit is for the project rather than for these sources.

**Original game:** Balatro by **LocalThunk**, published by Playstack. All Balatro
artwork, audio and text remain theirs; see [NOTICE](NOTICE) and
[PROVENANCE.md](PROVENANCE.md).

## License

**All rights reserved.** Copyright © 2026 Shawes, the PSPalatro authors. The C source, the
tests, the documentation and the assets this project generates for itself are that
holder's copyright, and no permission is granted to copy, modify, redistribute,
sublicense or sell them. The GPLv3 grant this repository carried until November 2026
is withdrawn; nothing here is offered under an open-source licence. [NOTICE](NOTICE)
states what this tree contains and does not; [PROVENANCE.md](PROVENANCE.md) records
the evidence, item by item.

Balatro is © LocalThunk / Playstack; this is an unaffiliated fan recreation, not
endorsed by or supported by either.
