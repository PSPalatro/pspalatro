# Hardware Abstraction Layer

## Purpose

Abstract PSP system calls behind portable interfaces for host testing.

## Modules

| Module | PSP Implementation | Host Test Stub |
|--------|-------------------|----------------|
| `hal_pad.c` | `sceCtrlPeekBufferPositive()` | Returns zeroed pad state |
| `hal_power.c` | `scePowerSetClockFrequency()` | No-op |
| `hal_rtc.c` | `sceRtcGetCurrentTick()` | `clock_gettime()` |
| `hal_display.c` | — | Framebuffer management |
| `hal_kernel.c` | `sceKernel*` | No-op stubs |
| `hal_audio.c` | `sceAudio*` | No-op stubs |

## Build Guard

- PSP build: direct PSP SDK calls (no guard needed — always compiled for PSP)
- Host test: `#ifndef HOST_TEST` guards PSP-only code in shared files
- Test stubs: `tests/unit/test_stubs.c` provides empty implementations

---
Last generated: 2026-07-18
