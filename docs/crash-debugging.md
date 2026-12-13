---
type: doc
status: done
area: debugging
tags: [crash, debugging]
---

# Crash-to-Source Debugging

**Current** — Crash to source: how to attribute a PSP crash.
Turning a PSP crash into a `src/file.c:line` — end to end.

## How it works

PSP-latro runs in user mode, so it has **no game-side exception handler**
(the PSP exception-registration API `pspDebugInstallErrorHandler` is
kernel-mode only and can't link into the user-mode build). The crash screen
is **PPSSPP's emulator log**: when the game hits an unhandled exception,
PPSSPP prints the faulting address (EPC/PC) and registers to its log. That
log is the input to the decode step.

```
game crashes (exception)
        │
        ▼
PPSSPP prints exception + registers to ppsspp.log
        │
        ▼
scripts/ppsspp-capture.sh extracts crash lines → ppsspp-crash.log
        │
        ▼
scripts/decode-crash.sh
   • extracts PSP user-RAM addresses (0x08800000–0x09ffffff) from the log
   • runs each through psp-addr2line -e <elf> <addr>
        │
        ▼
0x0880403c -> main at src/main.c:51
```

## 1. Get a crash log

- **PPSSPP capture**: `scripts/ppsspp-capture.sh` runs the game in PPSSPP,
  extracts crash signature lines into `ppsspp-crash.log` in the project
  root, and — since #953 — **automatically runs the decode step** when a
  crash is detected, appending the file:line results to the log.

## 2. Decode manually

```bash
# Defaults: picks up ppsspp-crash.log (or a crash.log on the memstick),
# then the release ELF pspalatro.elf
scripts/decode-crash.sh

# Explicit log + ELF
scripts/decode-crash.sh ppsspp-crash.log pspalatro.elf
scripts/decode-crash.sh path/to/crash.log build/dev/pspalatro_dev.elf
```

Output format: `0x<addr> -> function at src/file.c:line`.

### ELF requirements

| Build | ELF | Symbol fidelity |
|-------|-----|-----------------|
| Release (`make`) | `pspalatro.elf` (project root, unstripped) | Function names only; `-Ofast` has no `-g` line info — EPC + RA resolve to functions, not lines |
| Dev (`make dev`) | `build/dev/pspalatro_dev.elf` | Full `-O0 -g` — every address resolves with `file.c:line` |

`*.elf` is gitignored; rebuild before decoding. The script auto-detects the
release ELF, falling back to the dev ELF.

### What gets decoded

The script greps the log for hex tokens in the PSP user-RAM range
`0x08800000`–`0x09ffffff` (the ELF's link range). EPC/PC/RA lines from
PPSSPP's register dump match; data pointers and other non-code addresses
are dropped automatically because `psp-addr2line` returns no function for
them.

## 3. Smoke test

```bash
# Any address in the text segment of a freshly built ELF
scripts/decode-crash.sh <(echo "EPC=0x0880403c") pspalatro.elf
```

## Why EPC + RA

The MIPS exception return address is `EPC`; the link register is `RA` (`$31`).
Release builds omit the frame pointer, so a full backtrace isn't available —
but EPC (crash site) + RA (caller) are always present in the register dump,
and both decode to source.

## See Also

- [[docs/ARCHITECTURE|Architecture]]
- [[docs/project/WORKFLOWS|Workflows]]
- [[docs/architecture/c-api-reference|C API Reference]]
