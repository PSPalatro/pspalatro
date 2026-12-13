---
type: change
status: done
area: audio
tags: [chg, audio, sfx, 1829, investigation]
created: |
---

# CHG-1964-sfx-card-fan-enum-offset

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## What this is

Not a fix. #1829 asks for the **emitter** of eight `SFX_CARD_FAN` plays, and the
answer is: the premise is off by one enum value, and on current `main` the
defect does not reproduce.

Keyed to #1964, not #1829: `docs/changes/CHG-1829-harness-gameid-hold.md` is
already on `main`, and the record gate requires a unique id per record, so a
second landing of one issue needs its own issue (#1551).

## The measurement

A real session — booted, driven through menu → run setup → Start → blinds →
blind select → hand over the PPSSPP debugger, because the issue is explicit
that a warped-in session takes a different path and never reproduces the loop.
Verified on a release build of `github/main` (`v3260-dirty_d05d578a`, the only
tree difference from `main` being the log line added below), 2021 frames, one
hand entered:

| sfx | enum id | plays |
|---|---|---|
| `SFX_CARD_FAN` | **4** | **1** |
| `SFX_CARD_SLIDE` | 3 | 8 |

`enum SfxId` (`src/audio_api.h:56-60`) orders `SFX_BUTTON, SFX_CANCEL,
SFX_CARD_PLAY, SFX_CARD_SLIDE, SFX_CARD_FAN` — so the fan is **4**. The issue's
"fires 8 times (id 3)" is `SFX_CARD_SLIDE`, the per-card slide, and 8 slides for
an 8-card hand is correct behaviour, not a loop.

A call-site counter added at the sole `audio_play_sfx(SFX_CARD_FAN, ...)` line
(`src/events_actions.c`, the only one in the tree) fired **once**, at the frame
the hand was entered, with `stage=0, frames=0, drawn=8` — a single clean deal of
8 cards, deck 52→44. The fan is emitted once, as intended.

## The emitter instrumentation on `main` cannot name an emitter

CHG-1927 added `__builtin_return_address(0)` logging in
`audio_play_sfx_pitched`. It cannot work, for a reason worth keeping:

`audio_play_sfx` is a thin wrapper that tail-calls `audio_play_sfx_pitched`, so
level 0 in the pitched variant is the **wrapper's own** return address, identical
for all 158 direct call sites. Measured: menu-navigation plays of two different
sfx ids both reported `0x0880A114`, which `psp-addr2line` resolves to
`src/audio.c` — the wrapper, not a caller.

Level 1 is worse. From the wrapper, GCC constant-folds
`__builtin_return_address(1)` to `NULL` because the call is a tail call and the
outer frame does not exist. Adding `-fno-omit-frame-pointer` does **not** help:
the disassembly keeps a frame pointer (`sw ra,12(sp)`) and still emits
`move v0,zero` for the argument. Every level-1 address came back `0x00000000`.

So the "one address repeated = a single emitter" reading in CHG-1927's next step
was never going to distinguish anything — the address was the wrapper either way.

## The follow-up: naming the emitter from the frame that has it
The section above records that the log on `main` cannot name an emitter. This is that fix, landed in the same record because it is the same issue and the same call site — one issue holds one record.

## How the emitter is named

Read the address in the frame that **has** it — the entry point the caller actually
invoked — and hand it down.

- `src/sfx_emitter.h` (new) holds the label format and the log line. A header
  rather than inline code in `audio.c` for a specific reason: `src/audio.c` cannot
  be linked by a host suite (PSP headers, the Vorbis decoder) and no unit target
  links it. Putting the format in a header lets the suite and the shipped entry
  points execute the *same* code. A reimplementation in the test would be a copy,
  and a copy is precisely how the original drifted from the truth.
- `audio_play_sfx` reads `__builtin_return_address(0)` in its own frame and passes
  the formatted label to the shared body.
- `audio_play_sfx_pitched` does the same in its own frame. This is what makes the
  10 *direct* pitched callers distinguishable from wrapper callers — they were
  never behind the wrapper, so a wrapper-only fix could not have covered them.
- Both delegate to `audio_play_sfx_pitched_from(..., const char *emitter)`.

The label stays a raw return address, not a resolved name: resolving needs
`addr2line` against a matching unstripped ELF, which a PSP device does not have.
What changes is that the address is now *the emitter's*, so it is a usable input to
an offline resolve rather than a constant.

Two things deliberately kept. The log stays **unconditional** rather than
`DEBUG_PRINTF`, because the loop was reported from a player build and
`DEBUG_PRINTF` compiles to `((void)0)` without `-DDEBUG` — invisible exactly where
it is needed. And the address is formatted into a local buffer rather than passed
as a pointer, because `debug_log_event`'s `va_arg` dispatch knows only `_i` and
`_f`; any other suffix falls through to `dbg_str`, which would read the address as
a `char*` and walk it off the end. (`_i` was never correct for an address.)


### Follow-up notes

**The control test is what makes the rest of it mean anything.** The suite carries
two arrangements of the same call and asserts *both* outcomes:

| arrangement | three emitters produce |
|---|---|
| read in the entry point (fixed) | three distinct labels |
| read one frame deeper (pre-fix) | one identical label |

Measured: fixed → `0091F7C0`, `0091F7D8`, `0091F7F0`; pre-fix → `0091FA58`,
`0091FA58`, `0091FA58` for sfx ids 0/4/3. The pre-fix column reproduces the
`0x0880A114` measured on a player build, so the control fails if the defect
returns and the first column cannot pass vacuously.

**#1829's answer is unaffected by this PR.** Its 8× claim is a confirmed negative:
the eight plays are `SFX_CARD_SLIDE`, fired per card at `src/events_actions.c:383`
inside the `DRAW_CARD` loop that does `params[0]--`, while `SFX_CARD_FAN` fires
once at deal entry. Re-verified on current `main`: the fan call site is still the
**sole** `audio_play_sfx(SFX_CARD_FAN, ...)` in the tree (`grep` over `src/`
returns that one line, the enum, and the mixer case), so CHG-1964's "measured, only
call site" claim still holds and no follow-up issue is needed for it. This PR
changes what the log *can say*, not what the log says — it makes a recurrence
diagnosable; it does not establish why one was reported.

**Not addressed here:** the shop case from #1829 remains unreached by any scripted
path (#1766/#1820), and the player's original log is still not on this machine.

Refs: #1964 (CHG-1964, the measurement — merged via #1972), #1829 (sibling, one
investigation), #1927 (CHG-1927, the original instrumentation), #1838 (DEBUG boot,
fixed), #1766/#1820 (shop path unreached).

## What I did not establish

- **The player's original session is not on this machine.** The log the report
  cites (`~/.config/ppsspp/PSP/GAME/PSPalatro/debug.log`) is absent. The eight
  plays were measured on my own session, not theirs.
- **I reproduced one hand, not the shop.** The report also cites the shop, and
  the harness cannot pass run setup, so no scripted flow reaches mid-hand or
  shop. A second trigger path remains unexamined.
- **I cannot say the player's build was wrong.** The offset may be in how they
  read the id, or their build may genuinely differ from `main`. Their log is
  the evidence and it is not here.

## Tasks



- [x] Build `DEBUG=1`, confirm `addr2line` can name a site, deploy to a lane
- [x] Drive a real session into a hand over the debugger
- [x] Instrument the sole `SFX_CARD_FAN` call site
- [x] Measure: fan=1, slide=8, one hand
- [x] Show the on-`main` emitter log cannot name an emitter (two mechanisms)
- [ ] Reproduce the shop case — blocked on the run-setup navigation gap
      (#1766/#1820 follow-ups), no scripted path reaches it
- [ ] Re-measure against the player's own log if it can be supplied

## Context sync

- [x] No — the finding is recorded here and the enum order is stated inline in
      this record and at the call site. No audio doc exists to update (`docs/`
      has no `audio.md`), and creating one for a single enum-ordering note would
      add a document that has to be maintained for one fact.

## Notes

The instrumentation is left in place: a one-line log at the fan call site is
cheap, unconditional, and is what a future recurrence should be read against.
It logs the event's own `stage`, `frame_count` and `params[0]`, so a recurrence
shows immediately whether the event re-entered at stage 0 (re-push) or had its
stage reset underneath it.

Refs: #1829, #1927 (CHG-1927), #1825 (music, `7c6f062e`), #1823 (clip,
`7faaa791`), #1838 (DEBUG boot, fixed), #1766/#1820 (harness navigation).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
