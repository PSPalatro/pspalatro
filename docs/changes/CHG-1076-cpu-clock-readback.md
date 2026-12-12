---
type: change
status: archived
area: project
tags: [chg, cpu,clock,readback]
created: |
---

# CHG-1076-cpu-clock-readback

| Field | Value |
|-------|-------|
| Created | 2026-08-16 |
| Last updated | 2026-08-16 |
| Owner | <agent> |
## Context

v1.6 real-hardware bench pass (2026-08-15, PSP-38/#1063, R6 row) found a
pre-bench code gap: nothing in the codebase reads back the CPU clock —
`scePowerGetCpuClockFrequency*` is never called, so the bench row "verify
clock actually changed via scePowerGetCpuClockFrequency" cannot be done
on-device. The game only *sets* the clock (`hal_power_set_clock`) when
overclock is enabled and never confirms what the silicon actually reports.

Evidence:

- `src/main.c` — clock set only when `g_settings.overclock`; no readback anywhere.
- `src/hal/hal_power.c` / `src/hal/hal_power.h` — only `hal_power_set_clock`
  existed; no getter.
- grep: `scePowerGetCpuClockFrequency` / `scePowerGetCpuClockFrequencyInt`
  appeared nowhere in `src/`.

## Approach

Add a clock readback getter in the power HAL and log it once at init:

- `hal_power.h` / `hal_power.c` — new `hal_power_clock` struct
  (`cpu_mhz` / `bus_mhz` / `mem_mhz`) and `hal_power_get_clock()` wrapping
  `scePowerGetCpuClockFrequencyInt` / `scePowerGetBusClockFrequencyInt` /
  `scePowerGetMemoryClockFrequencyInt`.
- `src/main.c` `init_more_stuff()` — after the overclock set, read back the
  real frequencies and emit a structured `clock_readback` JSONL event
  (`DBG_CAT_INIT`, keys `cpu_mhz_i` / `bus_mhz_i` / `mem_mhz_i` per the
  debug-log `_i` int-suffix convention). Logged unconditionally so a
  non-overclocked boot still records the 222 MHz baseline, and an overclocked
  boot records 333 MHz — the bench row can be filled from the debug.log init
  lines.

PSP-only calls are guarded behind `#ifndef HOST_TEST` (acceptance criterion for
PSP-228): `hal_power_get_clock()` returns the PSP default baseline (222/111/166)
under `HOST_TEST`, and `test_stubs.c` provides a weak `hal_power_get_clock` so the
host unit-test build links even though `hal_power.c` itself is not compiled.

## Verification

- `make -C tests/unit` (host unit build) ✅ — exit 0.
- `make -C tests/unit run` (all 55 suites) ✅ — "All suites passed".
- `hal_power.c` syntax-checked with `-Wall -Wextra -Werror` against stubbed
  PSPSDK headers (no SDK on this host).
- PSP build gates (`make clean && make`, `make dev`, `make -j8`) not runnable
  on this host (no PSPSDK) — same as sibling PSP-38/42/45 runs.

## Files

- `src/hal/hal_power.h` — `hal_power_clock` struct + `hal_power_get_clock` decl.
- `src/hal/hal_power.c` — `hal_power_get_clock` implementation.
- `src/main.c` — init readback + `clock_readback` JSONL event.

## Context sync

- [x] No — change is internal, no context update needed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
