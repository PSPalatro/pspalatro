---
type: change
status: archived
area: project
tags: [chg, audio,decode,batching]
created: |
---

# CHG-1062-audio-decode-batching

| Field | Value |
|-------|-------|
| Created | 2026-08-16 |
| Last updated | 2026-08-16 |
| Owner | <agent> |
## Context

v1.6 research audit (PSP-26/#1054). Fresh `psp-gprof` (2026-08-15, audio **enabled**) showed the audio path is the dominant CPU consumer: **37.4 % menu / 52.4 % ingame** at `-O0` — music decode (`ov_read`) + resample + SFX mix refilling the ring buffer behind the ~43 Hz audiolib callback. The v1.5 audio-silence work (#1021/1022) fixed the audio-*disabled* case; the *enabled* case was never targeted. The game must hold 60 fps at 222 MHz on real hardware (`game_state.c:11`), and audio-ON is the largest standing consumer.

## Approach

`src/audio.c audio_update()` previously refilled **1–2 chunks per call**, each with its own `ov_read` decode pass, its own resample loop and its own dcache flush. Now it refills **up to 4 chunks per call** (decode-ahead, bounded by ring capacity):

- **One larger `ov_read` pass per batch** (`decode_target = batch × src_buffer_size`) — ~4× fewer decode invocations.
- **One resample pass per batch** into a 4-chunk temp, then `memcpy` into consecutive ring slots — identical per-chunk semantics (chunk c consumes decoded samples `c·size .. c·size+size-1`), same `inc`/gain math.
- **One dcache-flush set per batch** instead of per chunk.
- Ring invariants unchanged: refill triggers at `written < CHUNKS−3`, fills to `CHUNKS−1` — the buffer never drops below 5 chunks (~116 ms), so playback cannot starve; startup now fills 4 chunks instead of 2, so music starts at least as promptly.
- `+32 KB` static `.bss` (`batch_decode` 16 KB + `batch_out` 16 KB; release `.bss` ≈ 1.37 MB — negligible; DEBUG carve clamped by PSP-13 unaffected).

No audible change expected: same samples decoded, same resample/gain/SFX math, same ring cadence — just fewer, larger passes.

## Verification

- `make dev` ✅ · `make -j8` ✅ · `make test` (all suites, 76 PASS) ✅
- Boot: headless PPSSPP with **audio enabled** — boots clean, emulator healthy >5 min, 0 crash/exception markers (audio-on init under emulation is slow — the documented PSP-12 limit — so the callback/decode activity window was not fully reached in-session)
- **Pending** (environment-limited, same constraint as the audit profile): re-profile with audio ON (`psp-gprof`, -O0, PROFILE_SECONDS) to confirm `audio_callback`/decode share well under 20 % per the AC, plus an audible music/SFX check (needs a display/human or real hardware)

## Files

- `src/audio.c` — `audio_update()` decode-ahead batching; `temp_buffer` → `batch_decode` + `batch_out`; `AUDIO_DECODE_BATCH 4`.
- `docs/changes/INDEX.md` — this row.

## Context sync

- [x] No — internal perf change, no context update needed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
