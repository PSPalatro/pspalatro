# CHG-1880-unique-log-name

## The debug log can no longer be mistaken for another build's

## Cause

`src/main.c` initialised the logger with a hardcoded path:

```c
debug_log_init("ms0:/PSP/GAME/PSPalatro/debug.log", DBG_CAT_DEFAULT);
```

Under PPSSPP, `ms0:/PSP/GAME/PSPalatro/` always resolves to the **main
install**, regardless of which runtime directory was launched. There are 55
PSPalatro runtimes on the machine, so a run from any other directory silently
overwrote the main install's log.

**This was not a new observation.** `docs/audit/GOLDEN-AUDIT-2026-09-21.md:56`
already recorded it: *"Shared `~/.config/.../PSPalatro/debug.log` is
last-writer-wins across sessions; useless for attribution."* An independent
session reached the same conclusion days earlier and it was never fixed. The
audit note is left in place; it is still accurate about the directory.

## What it cost

On 2026-09-27 it produced a wrong conclusion directly. The main install's log
reported `v0.14.2-482-ge022b2e0` — a build **879 commits old** — written by a
run from `PSPalatroBGTest`. That string was quoted as the running build's
version, and the resulting report stated a #1846 build was on
`v3187_c5d20c1b` when it was not. It was caught only by hashing the EBOOT and
by `strings`-ing the binary, never by the log.

## The fix

The log name now carries the build identity already compiled in as
`GIT_VERSION`:

```
ms0:/PSP/GAME/PSPalatro/debug_<tag>_<commit>.log
```

There is no API in this SDK to ask a module for its own path — no
`sceIoGetModuleFileName` in PSPSDK's headers — so the directory cannot be
derived at runtime. Encoding identity in the name is the available lever, and
it also prevents concurrent runs on one card overwriting each other.

`PSP_LOG_DIR` remains overridable at compile time for a run that needs to
target a specific directory deliberately.

With #1857 in place the name also carries `-dirty`, so a log produced by an
uncommitted build says so in its own filename.

## Scope

Fixes collision and attribution. It does **not** make a log follow its own
runtime directory — that is not possible with this SDK. A `PSPalatroBGTest`
run still writes into `PSPalatro/`, but into a file named after itself, so the
two can no longer be confused.

`docs/qa/hardware-bench.md` documented the old fixed filename and would have
given a wrong path for a real-hardware bench run; updated to the pattern.

## Evidence

- Binary contains `ms0:/PSP/GAME/PSPalatro/debug_v3197-dirty_0c126115.log`
- Runtime check: the file was created and written (198 frames), and its **name
  matches its contents** — `"v":"pspalatro_v3197-dirty_0c126115"`. The mismatch
  that produced the wrong conclusion is now impossible by construction.
- Build exit 0; unit suite 42/42, exit 0.
