---
type: doc
status: done
area: project
tags: [guide, tutorial, onboarding]
priority: p1
---

# User Guides & Tutorials

**Current** — onboarding for a new developer: toolchain, build, test, and where the documents live.

**TL;DR:** Guides for new developers joining the project.

## Overview

This guide helps new developers get started with PSP-latro development.

## Quick Start

### 1. Clone Repository

```bash
git clone https://github.com/scotthawes/PSP-latro.git
cd PSP-latro
```

### 2. Install Toolchain

```bash
# Install pspdev
brew install pspdev/pspdev/pspdev

# Verify installation
psp-gcc --version
```

### 3. Build

```bash
make
```

### 4. Test

```bash
# Launch PPSSPP
open -a PPSSPPSDL build/PSP_EBOOT.PBP
```

## Development Environment

### Required Tools

| Tool | Purpose | Install |
|------|---------|---------|
| PSPSDK | PSP development | `brew install pspdev/pspdev/pspdev` |
| PPSSPP | PSP emulator | Download from ppsspp.org |
| Git | Version control | Pre-installed |
| Node.js | PPSSPP MCP | `brew install node` |

### Optional Tools

| Tool | Purpose | Install |
|------|---------|---------|
| Obsidian | Documentation | Download from obsidian.md |
| OpenCode | AI coding | Install OpenCode |
| Hermes | AI agent | Install Hermes |

## Documentation

### Obsidian Vault

The project uses Obsidian for documentation:

- **Location:** `<local>/PSP-latro-clean`
- **Entry point:** `HOME.md`
- **Docs:** `docs/` directory

### Key Documents

| Document | What it is |
|----------|------------|
| `docs/STATUS.md` | Current project status |
| `docs/ARCHITECTURE.md` | Architecture overview |
| `docs/design/specs/` | Screen specifications |
| `docs/pspsdk/` | PSP SDK references |

## Workflow

### 1. Understand Requirements

- Read the issue or task
- Check `docs/design/specs/` for screen specs
- Check `docs/feature-parity.md` for parity status

### 2. Orient

```bash
# Use OpenLore to understand code structure
npx openlore orient --task "how does [feature] work"
```

### 3. Implement

- Follow existing patterns
- Use templates from `docs/templates/codegen.md`
- Keep commits atomic

### 4. Test

```bash
# Build
make

# Test in PPSSPP
open -a PPSSPPSDL build/PSP_EBOOT.PBP
```

### 5. Document

- Update relevant docs
- Add See Also links
- Update `docs/README.md` if new doc

## Common Tasks

### Adding a New Screen

1. Read `docs/templates/codegen.md`
2. Create `src/screen/[name].c`
3. Create `src/screen/[name].h`
4. Add to `src/main.c` includes
5. Create `docs/design/specs/[name].md`
6. Test in PPSSPP

### Adding a New Joker

Jokers are rows in a table, not one file each:

1. Read `docs/templates/codegen.md` and `docs/design/specs/jokers.md`
2. Add the effect's row to the table in `src/joker_effect_table.c`
3. Wire any new trigger into the dispatch in `src/events_joker_table.c`
4. Test in PPSSPP

### Fixing a Bug

1. Understand the issue
2. Use OpenLore to find code: `npx openlore search_code "function_name"`
3. Fix the issue
4. Test in PPSSPP
5. Update docs if needed

## Getting Help

### Documentation

- `docs/README.md` — Documentation index
- `docs/architecture/game-systems.md` — Game systems
- `docs/architecture/c-api-reference.md` — API reference

### Tools

- OpenLore: `npx openlore orient --task "what you need"`
- Obsidian: Search docs with `Cmd+O`
- GitHub: Check issues and PRs

### Community

- GitHub Issues: Ask questions
- Discord: Join the community

## See Also

- [[docs/README|Documentation Map]]
- [[docs/project/WORKFLOWS|Workflows]]
- [[HOME|Back to Home]]
