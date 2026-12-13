# Architecture Review

## Role: Senior Architect / Oracle

Review PSP-latro's architecture for design issues, tech debt, and improvement opportunities.

## Architecture overview

- 9-layer architecture: HAL → platform → game core → domain → events → rendering → UI → screens → input
- Unity build: all `.c` `#include`d from `main.c`
- Static pool allocator (256-slot) for UI nodes
- Automated event queue for deferred animation/scoring
- Game state machine with stage/substage transitions

## What to evaluate

- Layer boundaries: does each layer only depend on layers below it?
- Dependency direction in `#include` graph
- State machine complexity — are there too many states?
- Event queue design — is it leaky or over-engineered?
- Static pool sizing — are 256 slots enough?
- Unity build implications — `static` collisions, compile time
- PSP-specific: memory layout, cache-friendly access patterns

## Known constraints

- `src/screen/`, `src/ui/ui.c`, `src/ui/ui_screens.h`, `src/draw_core.c`, `src/graphics.c` — ScreenDef rewrite in progress, check before touching
- `docs/ARCHITECTURE.md` — system architecture reference
- `docs/skill_gaps.md` — known knowledge gaps

## Tasks

- [ ] Review include graph for dependency violations
- [ ] Check state machine for unnecessary complexity
- [ ] Evaluate static pool and event queue design
- [ ] Recommend refactors with clear rationale
- [ ] Write findings to `docs/`
