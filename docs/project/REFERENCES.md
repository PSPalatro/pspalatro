---
type: doc
status: done
area: project
tags: [references]
---

# PSPalatro Reference Documents

**Current** — Index of the reference documents and type definitions.
Index of project-specific reference documentation. Read these for deep domain knowledge.

## Architecture

| Document | Path | Contents |
|---|---|---|
| Architecture | `docs/ARCHITECTURE.md` | Build system, layered architecture, main loop, state machine, input system, UI tree, save/load, asset pipeline, PSP constraints, testing |

## Porting

| Document | Path | Contents |
|---|---|---|
| Lua→C porting | `docs/porting/lua-to-c-psp.md` | Porting workflow, LÖVE API mapping decisions |

The per-domain skill library that used to live in `.opencode/skills/` was retired with the opencode
platform (#1384). It is recoverable from history: `git show <commit>:<path>` against any commit
before the retirement, for example `git show 102cb826^:.opencode/skills/psp-rendering/SKILL.md`.

## Workflow Docs

| Document | Path | Contents |
|---|---|---|
| Build/Test/Deploy | `docs/project/WORKFLOWS.md` | Build, test, asset pipeline commands |
| Git Workflow | `docs/project/GIT_WORKFLOW.md` | Feature branch flow, sandbox fixes |
| Change Records | `docs/project/CHANGE_RECORDS.md` | CHG doc lifecycle, what needs a record |
| Skill Gaps | `docs/skill_gaps.md` | PSP gotchas: swizzle limit, color format, build pitfalls |

## Type Definitions

| File | Path | Contents |
|---|---|---|
| Core types | `src/types.h` | Settings, input state, display info (436 lines) |
| Game types | `src/game_types.h` | All game structs: cards, jokers, scoring, shop, profile (1720 lines) |
| Game constants | `src/game_constants.h` | Enums and constants |
| Global include | `src/global.h` | Master include list (38 headers) |

## Scripts

| Script | Path | Purpose |
|---|---|---|
| Pre-merge check | `scripts/pre-merge-check.sh` | Clean build + unit tests |
| Sandbox run | `scripts/sandbox-run.sh` | Isolated worktree execution |
| Asset check | `scripts/check-assets.sh` | PSP asset constraint validation |
| Skill audit | `scripts/skill-audit.py` | SKILL.md format validation |
| Claim check | `scripts/pre-flight-claim-check.sh` | Prevent duplicate work across sessions |
| Unpack .love | `scripts/unpack_all_love.sh` | Extract Lua sources |
| Repack .love | `scripts/repack_love.sh` | Repack Lua sources |
| Bake frames | `scripts/bake_frames.c` | Pre-render animation frames |

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
