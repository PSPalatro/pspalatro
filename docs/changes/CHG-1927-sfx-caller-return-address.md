# CHG-1927-sfx-caller-return-address

## What

`src/audio.c`, `audio_play_sfx_pitched` — log `__builtin_return_address(0)`
on every SFX play, with the sfx id and the stage/substage.

## Why

#1829 reports `SFX_CARD_FAN` firing 8x with the pad idle. The call site is not
in doubt: `src/events_actions.c:348` is the only call site in the tree. What is
doubtful is the *emitter* — a host harness showed the draw event plays the fan
exactly once per deal, so eight plays cannot come from one looping deal.

The previous attempt to attribute the eight plays resolved a return address to
the nearest preceding symbol in `nm` output. That is unsound in this build:
`src/main.c` is a unity TU that `#include`s dozens of `.c` files, so
"nearest preceding symbol" is not the function that made the call. Logging the
raw address lets `addr2line -f -e pspalatro.elf` name the real emitter.

## Notes

- Unconditional, not `DEBUG_PRINTF` — that macro compiles to `((void)0)`
  without `-DDEBUG`, and the report came from a player build. A DEBUG-only log
  would reproduce the original blind spot.
- The address is formatted with `snprintf` into a `char[16]` and logged as
  `ret_s`. `debug_log_event`'s `va_arg` dispatch (`src/debug_log.c:388-412`)
  handles only `_i` and `_f`; any other suffix falls through to `dbg_str`, which
  would read the address as a `char*` and walk it as a string.
- Requires a build with symbols to be useful: `make DEBUG=1` (unstripped, `-g`).
  #1838 (that build not booting) is fixed by `30c0f96c`.

## Status

Builds clean at `DEBUG=1` and `DEBUG=0`; `make -C tests/unit run` passes.
**Not verified at runtime** — the licensed runtime archive
(`Balatro V0.11/game.love`, Makefile:504) is absent on the machine this was
written on, so the game cannot boot and no `sfx_play` line has been observed.

## Next step

On a machine with the runtime archive: run it, open a hand, then for each
`sfx_play` line with `id` 3 run `addr2line -f -e pspalatro.elf 0x<ret>`.
Eight distinct addresses = eight call sites. One address repeated = a single
emitter re-entered, named by addr2line.
