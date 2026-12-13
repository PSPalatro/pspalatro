---
type: doc
status: done
area: project
tags: [context]
---

# PSP-latro Project Context

**Current** — Identity, platform constraints, conventions, key files.

## Identity

**PSP-latro** — A fan recreation of **Balatro** (poker roguelike deckbuilder) for Sony's **PlayStation Portable**. Written in C using the PSPSDK toolchain. Module name: `PSPalatro`.

## Platform Constraints

| Constraint | Value |
|---|---|
| Screen | 480x272 (framebuffer 512x272) |
| RAM | ~24 MB usable (after kernel + buffers) |
| CPU | MIPS R4000 @ 333 MHz (overclocked) |
| GPU | Fixed-function GU via pspgu/pspgum |
| Textures | Swizzled, power-of-2, ABGR32 or CLUT4/8 |
| Audio | OGG Vorbis streaming + SFX via pspaudiolib |
| Threading | Single-threaded (main thread only) |
| Heap | `PSP_HEAP_SIZE_KB(-1)` — use all available RAM |

## Architecture

- **Unity build** — all `.c` files `#include`d from `main.c`, single `main.o` compilation unit
- **9-layer architecture** — HAL → platform → game core → domain → events → rendering → UI → screens → input
- **256-slot static pool allocator** for UI nodes (no heap allocation for UI)
- **Automated event queue** — deferred animation/scoring pipeline
- **Game state machine** — stage/substage transitions with screen-layer management

## Conventions

- **C99** with PSPSDK extensions
- **PSP-specific flags**: `-G0 -O3 -fno-tree-vectorize -fno-tree-slp-vectorize -ffunction-sections -fdata-sections` (`-Ofast` powers the console off at run start, #2667)
- **No dynamic allocation** in hot paths — use static pools and fixed arrays
- **Branching**: one issue = one worktree + branch `issue/<N>-<slug>` off `github/main`, the
  only integration line (`github/developer` was retired in #1349, and the older gitflow
  `develop`/`master` model with it)
- **Commits**: semantic (`feat:`, `fix:`, `chore:`)
- **Pre-commit hook**: runs the fast lane only (`scripts/pre-commit-checks.sh` — change
  record, conflict markers, context references, semgrep hard rules, staged
  `clang-format`, asset constraints, texture manifest, and the docs corpus). The clean
  build + unit tests are **not** in the commit path: run `make pre-merge-check` before
  pushing
- **Pre-push hook**: runs `scripts/pre-push-checks.sh` — the seconds-scale corpus
  invariants (the docs corpus, and committed conflict markers) at the last local moment
  before a ref leaves the machine, which is the only one left with CI refused
  account-wide (#1532). Documented escape: `PSP_LATRO_SKIP_PRE_PUSH=1`
- **Integration line**: `github/main` only. It carries no server-side protection (the repo's
  plan cannot enforce rulesets, so `required_status_checks` is empty) — the local
  `make pre-merge-check` plus the change-record gate are the real gates
- **Test style**: custom assertion-based, host-side with `-DHOST_TEST`

## Key Files

| File | Purpose |
|---|---|
| `src/main.c` | Entry point, unity build root |
| `src/global.h` | Master include (38 headers) |
| `src/types.h` | Core types (436 lines) |
| `src/game_types.h` | Game-specific types (1720 lines) |
| `src/game.c` | Game loop, state transitions |
| `src/game_state.c` | State initialization, restart |
| `src/draw_core.c` | Top-level render loop |
| `src/automated_events.c` | Event queue system |
| `Makefile` | Build system (PSPSDK-based) |

## Hard Rules

1. Do not touch files in `src/screen/`, `src/ui/ui.c`, `src/ui/ui_screens.h`, `src/draw_core.c`, `src/graphics.c`, `src/graphics_api.h`, `src/main.c` without checking for
   concurrent ScreenDef work
2. Do not use `malloc`/`free` in hot paths
3. Do not add new dependencies — PSP SDK + bundled libs only
4. Always verify PSP build after C changes: `make clean && make`
5. Always run tests after changes: `make -C tests/unit && make -C tests/unit test`

## File Access Rules

Agents operate under these write restrictions:

| Scope | Action |
|-------|--------|
| `src/`, `tests/`, `scripts/`, `docs/` | Write allowed |
| `assets/`, `.github/`, `.maestro/playbooks/` | Write allowed |
| root config files (`Makefile`, `AGENTS.md`, `.gitignore`, etc.) | Write allowed |
| `.git/`, `node_modules/`, third-party directories | Never write |
| `Balatro V0.11/` | Read-only (user-provided copyrighted assets) |
| Outside working directory | Never write |

Always use file-based handoffs between agents. Write a spec/contract file, then let the next agent read it.

## Key Documentation

- `docs/ASSETS.md` — the canonical asset pipeline; swizzle limit (512px), tile system, shop layout
  (`docs/archive/texture_pipeline.md` is superseded and kept only as history)
- `docs/README.md` — the documentation map: every document with its status
- `docs/skill_gaps.md` — Knowledge gaps discovered: PSP rendering, build system, codebase architecture
- `docs/project/RUNTIME_PNG_RELOAD.md` — Runtime PNG hot-reload cheat-sheet: SELECT+START trigger, reload surface, manifest tier split, limitations
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
