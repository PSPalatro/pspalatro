# CHG-1823-audio-clip

| Field | Value |
|-------|-------|
| Created | 2026-09-25 |
| Last updated | 2026-09-25 |
| Owner | build agent |

## Context

Player report: "the sound and music is not doing very well. Can be quite
corrupted at times." #1823.

The SFX mixer applied a cubic "soft clip" per sample, per voice
(`src/audio.c:355-368`, added in `f03c1d77`):

```c
if (mixed_l > 16384 || mixed_l < -16384) {
    fl = (float)mixed_l / 32767.0f;
    fl = fl * (1.5f - 0.5f * fl * fl);
    ...
}
```

That cubic is unity at `fl=0` and `fl=1` but **inflates everything in
between** (1.375x at half scale). It is a boost, not a limiter.

## Change

- `src/audio_api.h` — new `audio_mix_clip()`: a true saturating clip to
  `[-32768, 32767]`. In the header, beside `audio_sfx_step_fp`, so the
  mixer and the host tests share one definition and cannot drift.
- `src/audio.c` — the mixer calls it in place of the cubic. Clipping stays
  where the sum is formed; the per-voice loop order is unchanged, because
  saturating an already-saturated sum is idempotent, so there is no
  compounding to restructure.
- `tests/unit/test_audio.c` — three cases: identity across the 16-bit
  range, saturation at both rails, and monotonic-with-no-step-above-1-LSB.

## Why the cubic was never needed

`f03c1d77` added it to prevent an SFX integer overflow. The 64-bit
multiplies in `b154deaf` and `777285cc` had already made that overflow
unreachable, so the cubic was left doing damage it was never required to
prevent. `f03c1d77`'s own gate at 16384 shows the intent was "leave quiet
signals alone" — which it did, and which was the only thing it did well.

## Verification

Host: 3 new cases pass, full `make all` green, PSP `EBOOT.PBP` links.

**Mutant control**: restoring the cubic inside `audio_mix_clip` aborts the
suite (RC=134). Reverted, clean run RC=0.

## The size of the defect

Sweeping the full 16-bit range, old vs new:

| input | old | new | old error |
|-------|-----|-----|-----------|
| 16384 | 16384 | 16384 | +0 |
| 16385 | **22528** | 16385 | **+6143** |
| 18000 | 24284 | 18000 | +6284 |
| 24000 | 29562 | 24000 | +5562 |
| 32767 | 32767 | 32767 | +0 |

**32,763 of 65,536 full-scale samples — exactly the top half — were
altered by the old path**, worst error +6284. It was not a safety limiter;
it rewrote the loud half of any signal that crossed half scale. Samples
below the knee were always bit-identical, which is exactly why the report
reads "at times".

Running it per voice compounded this further: voice N+1 read a `dst[i]`
that voice N had already boosted.

## Not done here

`g_audio_buffer.written` is a plain `int` written by the main thread
(`audio.c:395`) and decremented by the audio interrupt (`audio.c:147`),
with `read_pos`/`write_pos` equally unguarded — no atomic, no memory
barrier. On the R4000 that ordering is not guaranteed, so the interrupt
can observe a stale count and underrun. Unprovable from the host, so it is
recorded in #1823's secondary section rather than changed blind.

Real-hardware confirmation of the audible result is #1063.
