---
type: doc
status: done
area: build
tags: [testing, automation, mcp]
priority: p0
---

# PPSSPP Automation Guide

**Current** — driving PPSSPP from an agent: the debug bridge, input simulation, memory inspection.

**TL;DR:** Use PPSSPP MCP for automated testing — screenshots, input simulation, memory inspection. Works in OpenCode and Hermes.

## Overview

PPSSPP MCP provides programmatic access to the emulator for:
- Automated visual testing (screenshots)
- Input simulation (button presses)
- Memory inspection (read/write)
- Crash analysis (registers, memory dump)

## Setup

### Prerequisites

1. PPSSPP installed (`open -a PPSSPPSDL`)
2. Game running (`build/PSP_EBOOT.PBP`)
3. MCP server configured (see below)

### OpenCode Config

Already configured in `~/.config/opencode/opencode.json`:

```json
{
  "mcpServers": {
    "ppsspp": {
      "command": "bash",
      "args": ["scripts/ppsspp-mcp-wrapper.sh"],
      "env": {
        "PPSSPP_HOST": "127.0.0.1"
      }
    }
  }
}
```

### Hermes Config

Already configured in `~/.hermes/config.yaml`:

```json
mcp_servers:
  ppsspp:
    command: bash
    args:
      - scripts/ppsspp-mcp-wrapper.sh
    env:
      PPSSPP_HOST: 127.0.0.1
```

## Usage Patterns

### Visual Testing

```
Take a screenshot of the current game state in PPSSPP
```

**Use case:** Verify UI rendering, compare against golden frames.

### Input Simulation

```
Press the down button twice, then cross in PPSSPP
```

**Sequence format:** `button[:frames] | wait:<ms>`

```
down,down,cross,wait:2000,cross
```

**Use case:** Navigate menus, test input flow.

### Memory Inspection

```
Read 64 bytes from memory address 0x08800000 in PPSSPP
```

**Use case:** Debug state, verify memory layout.

### Crash Analysis

```
Get game info and registers from PPSSPP
```

**Use case:** Triage crashes, understand state at failure.

## Automated Test Workflow

### 1. Launch and Connect

```bash
# Start PPSSPP with game
open -a PPSSPPSDL build/PSP_EBOOT.PBP

# Wait for debugger port
sleep 3
bash scripts/ppsspp-port.sh
```

### 2. Run Test Sequence

```bash
# Via MCP in OpenCode/Hermes
# 1. Take initial screenshot
# 2. Simulate input
# 3. Take final screenshot
# 4. Compare
```

### 3. Capture Results

```bash
# Screenshots saved to PPSSPP screenshots directory
ls ~/Documents/PPSSPP/Screenshot/
```

## Batch Testing

For multiple test cases, use batch mode:

```bash
# Single WebSocket connection
node scripts/ppsspp-debug.cjs batch "
  info |
  read 0x08800000 64 |
  press cross |
  wait:1000 |
  read 0x08800000 64
"
```

## Memory Map Reference

| Address Range | Content |
|---------------|---------|
| `0x08000000-0x08FFFFFF` | VRAM (video memory) |
| `0x08800000-0x08FFFFFF` | User memory (game data) |
| `0x04000000-0x04FFFFFF` | Framebuffer |

## Environment Variables

| Variable | Default | Description |
|----------|---------|-------------|
| `PPSSPP_HOST` | `127.0.0.1` | PPSSPP host address |
| `PPSSPP_PORT` | (auto) | Debugger port (auto-discovered) |
| `PPSSPP_INI` | `~/.config/ppsspp/PSP/SYSTEM/ppsspp.ini` | Config path |

## See Also

- [[docs/testing/ppsspp|PPSSPP Testing Guide]]
- [[docs/ARCHITECTURE|Architecture]]
- [[HOME|Back to Home]]
