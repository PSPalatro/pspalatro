---
type: doc
status: done
area: audio
tags: [change, audio, sfx, 1829, 2429]
---

# CHG-2429-sfx-position-overflow

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

A player-reported defect (kept open as #1829): while idle in a round, sounds begin
to repeat on top of the music. The first reading of the evidence blamed
`SFX_CARD_FAN` firing eight times; that was wrong — the eight plays are
`SFX_CARD_SLIDE`, the per-card deal, and `SFX_CARD_FAN` fires once (CHG-1964).

The real defect is a voice that never ends. The mixer held a voice's playback
position as a signed 32-bit 16.16 fixed-point value:

```c
int sfx_pos_fp = sfx->read_pos << 16;
```

`read_pos << 16` overflows the moment `read_pos` reaches 32768 — `0x80000000`,
negative. `si` then goes negative, the voice reads out-of-bounds memory, and
`read_pos` never satisfies `>= num_samples`, so the voice loops indefinitely. At
44.1 kHz, 32768 samples is ~0.74 s: **every SFX longer than that was affected**,
not just the one reported.

## Approach

Widen the position to 64-bit, and put the conversion in two `static inline`
helpers in `src/audio_api.h` so the mixer and the host suite share one definition
and cannot drift — the same shape as `audio_sfx_step_fp` and `audio_mix_clip`.

```c
static inline long long audio_sfx_pos_fp(int read_pos) { return (long long)read_pos << 16; }
static inline int audio_sfx_pos_samples(long long pos_fp) { return (int)(pos_fp >> 16); }
```

The mixer uses them for the position load, the per-sample index, and the write-back.
No behaviour change for samples shorter than 32768 samples: the arithmetic is
identical, only the accumulator is wider.

## Measurement

A throttled `sfx_active` log was added to the mixer (temporary, removed in this
branch) and read on device while idle in a round. The stuck voice is `id=4`
(`SFX_CARD_FAN`, `cardFan2.ogg`), `n_samples=33782`, `rate=44100`, and its position
**goes negative and cycles** without ever reaching the end:

| frame | voices | first id | pos | n_samples |
|---|---|---|---|---|
| 629 | 4 | 4 | 10240 | 33782 |
| 647 | 3 | 4 | -24576 | 33782 |
| 696 | 3 | 4 | -28672 | 33782 |
| 739 | 2 | 4 | -32768 | 33782 |
| 789 | 2 | 4 | 28672 | 33782 |

`sfx_play` count over the same idle window was 19 (total triggers, not per-frame):
the sound is neither re-triggered nor a normal one-shot — it is a single voice that
never stops, which is what the player hears repeating.

## Tasks

- [x] Add `audio_sfx_pos_fp` / `audio_sfx_pos_samples` to `src/audio_api.h`
- [x] Use them in `src/audio.c` (position load, per-sample index, write-back)
- [x] Host case `test_sfx_position_does_not_overflow` in `tests/unit/test_audio.c`
- [x] Confirm the defect on device (position cycles negative while idle)
- [x] Confirm the fix on device (no repeat while idle)

## Verification

- [x] `./tests/unit/test_audio` green, including the new case, under
      `-fsanitize=undefined` (the same shift UBSan flags)
- [x] The new case is a control: it asserts `audio_sfx_pos_fp(32768) > 0`, which a
      reverted 32-bit helper fails
- [x] On device (PPSSPP): idle in a round with the fix — no repeating sound

## What I did not establish

- Which other SFX are longer than 32768 samples. The defect is length-dependent, so
  `cardFan2.ogg` is the one that reproduces on a normal hand; any other long sample
  (win, explosion, gong) had the same latent defect and is fixed by the same change,
  but was not individually exercised.
- Why the player's original session read eight fan plays. The eight are
  `SFX_CARD_SLIDE` (CHG-1964); the fan is emitted once.

## Context sync

- [x] No — change is internal to the mixer; the position contract is stated inline
      in the header helper and this record. No key path or architecture doc changed.

## Notes

- The position is a voice-local accumulator, not sample state, so widening it
  touches nothing else. `struct SfxSource.read_pos` stays `int` (a sample index,
  bounded by `num_samples`); only the fixed-point intermediate is 64-bit.
- 64-bit multiply in the mix inner loop was already present (`long long sfx_l`), so
  this adds no new 64-bit cost beyond the accumulator add.

## See Also

- [[docs/changes/CHG-1964-sfx-card-fan-enum-offset|CHG-1964]] — the enum-offset
  measurement that showed the "eight plays" were `SFX_CARD_SLIDE`
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
