---
type: doc
status: done
area: build
tags: [testing, ppsspp, emulator]
priority: p0
---

# PPSSPP Testing Guide

**Current** — PPSSPP setup, debugger commands and troubleshooting for testing this build.

**TL;DR:** PPSSPP is the PSP emulator used for testing. Use the debugger WebSocket for automated testing, memory inspection, and input simulation.

## Overview

PPSSPP runs the PSP binary (EBOOT.PBP) and exposes a debugger WebSocket for automation. The port is dynamic per launch — never hardcode it.

## Quick Start

### Launch PPSSPP

```bash
# From project root
open -a PPSSPPSDL build/PSP_EBOOT.PBP

# Or with debug logging
PPSSPP_LOG_LEVEL=debug open -a PPSSPPSDL build/PSP_EBOOT.PBP
```

### Find Debugger Port

```bash
# Auto-discover port
bash scripts/ppsspp-port.sh

# Output: 52398 (or whatever port PPSSPP chose)
```

### Connect Debugger

```bash
# Direct WebSocket connection
node scripts/ppsspp-debug.cjs info

# Or via MCP (in OpenCode/Hermes)
# Use mcp_ppsspp_* tools
```

## Debugger Commands

### Game State

```bash
# Get game info
node scripts/ppsspp-debug.cjs info

# Get CPU registers
node scripts/ppsspp-debug.cjs regs

# Read memory (hex dump)
node scripts/ppsspp-debug.cjs read 0x08800000 64
```

### Input Simulation

```bash
# Single button press
node scripts/ppsspp-debug.cjs press cross

# Sequence with delays
node scripts/ppsspp-debug.cjs press "down,down,cross,wait:2000,cross"

# Available buttons:
# cross, circle, triangle, square
# up, down, left, right
# start, select, ltrigger, rtrigger, home
```

### Breakpoints

```bash
# Add breakpoint
node scripts/ppsspp-debug.cjs bp add 0x08804000

# List breakpoints
node scripts/ppsspp-debug.cjs bp list

# Remove breakpoint
node scripts/ppsspp-debug.cjs bp remove 0x08804000
```

### Crash Triage

```bash
# Analyze crash at current PC
node scripts/ppsspp-debug.cjs triage

# Analyze crash at specific address
node scripts/ppsspp-debug.cjs triage 0x08800100
```

## MCP Integration

### Available Tools

| Tool | Description |
|------|-------------|
| `mcp_ppsspp_get_game_info` | Get game and CPU state |
| `mcp_ppsspp_read_memory` | Read bytes from PSP memory |
| `mcp_ppsspp_press_button` | Simulate button input |
| `mcp_ppsspp_take_screenshot` | Capture frame |

### Usage in OpenCode

```
Use PPSSPP to take a screenshot of the current game state
```

### Usage in Hermes

```
Read the first 64 bytes from memory address 0x08800000 in PPSSPP
```

## Batch Operations

For flaky builds, use a single WebSocket connection:

```bash
# Run multiple commands over one connection
node scripts/ppsspp-debug.cjs batch "info | read 0x08800000 32 | bp list"
```

## Troubleshooting

### Port Not Found

```bash
# Check if PPSSPP is running
ps aux | grep -i ppsspp

# Check if port is listening
lsof -i :52398  # (replace with actual port)
```

### Connection Refused

1. Ensure PPSSPP is running
2. Check port: `bash scripts/ppsspp-port.sh`
3. Verify WebSocket: `node scripts/ppsspp-debug.cjs info`

### Debug Logging

```bash
# Enable PPSSPP debug log
PPSSPP_LOG_LEVEL=debug open -a PPSSPPSDL build/PSP_EBOOT.PBP

# Check log
tail -f ~/Library/Logs/PPSSPP.log
```

## See Also

- [[docs/testing/automation|Automation Guide]]
- [[docs/ARCHITECTURE|Architecture]]
- [[HOME|Back to Home]]
