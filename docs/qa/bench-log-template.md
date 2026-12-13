---
type: doc
status: done
area: project
tags: [bench,log,template]
---

# Hardware bench log — <date>

**Reference** — The template a hardware bench log entry starts from.
Copy this file, fill it in during the pass, and keep the raw `debug.log` beside it. Protocol
and per-row actions: `docs/qa/hardware-bench.md`.

## Run identity

| field | value |
|-------|-------|
| Device | <PSP-1000 / PSP-2000 / PSP-3000, region> |
| Firmware | <e.g. 6.61> |
| Memory Stick | <UMA / PRO Duo, capacity> |
| Build | <`make version` output, e.g. v2656_f218e634> |
| Build flags | `make DEBUG=1` <+ overclock on/off in settings, audio on/off> |
| Log | `<stick>/PSP/GAME/PSPalatro/debug.log` (attach; bytes: <n>) |
| Operator | <name> |

Report: `scripts/bench-log-report.py <log> --expect-clock <222|333>` — paste its output, or
the parts that apply, next to each row below.

## Rows

| # | Subsystem | Verdict | Evidence | Notes |
|---|-----------|---------|----------|-------|
| R1 | Audio-on init | <pass/fail/N-A> | `audio_callback_len` = <len> frames (expected 1024 frames = 4096 B) | <clicks, dropouts, hours played> |
| R2 | Power/suspend | | `suspend_cb` bits: <decoded>; round intact after resume: <y/n> | <anything odd at resume> |
| R3 | Save during power loss | | phase pulled at: <tmp / dst→bak / tmp→dst>; next boot: <loaded / recovered from .bak> | <loss window observed> |
| R4 | Memory-stick FAT | | second stick: <UMA / PRO Duo>; saves+loads: <ok/fail> | <variance vs the first card> |
| R5 | VRAM/framebuffer | | `golden-frame-diff.py` vs golden: <px over tolerance> / <652 budget> | <any visible corruption> |
| R6 | CPU frequency | | `clock_readback`: <cpu/bus/mem> then <cpu/bus/mem> with overclock | <felt 60 fps at 222? thermals at 333?> |
| R7 | Input on silicon | | PAD at rest: Lx <> Ly <> BTN <hex>; drift over <n> min: <> | <ghost presses, latency> |

Add rows rather than overloading one: a pass is several boots (default, overclock, audio-off,
after a power pull), and each boot is its own observation.

## Failures

Any row that fails becomes its own issue with the reproduction attached — the log, the exact
steps, and the observed value against the expected one. List them here with their issue
numbers so the bench log is the index into the fixes:

| row | observed | expected | issue |
|-----|----------|----------|-------|
| | | | #<n> |

## What this pass did not cover

State the gaps explicitly, so a green table is not read as more than it is:

- <e.g. only one stick model tested>
- <e.g. no battery pull at the dst→bak phase>
- <rows left to the next session>
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
