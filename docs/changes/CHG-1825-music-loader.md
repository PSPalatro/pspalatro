# CHG-1825-music-loader

| Field | Value |
|-------|-------|
| Created | 2026-09-26 |
| Last updated | 2026-09-26 |
| Owner | build agent |

## Context

Player report: "we seem to get the same noise cycling instead of music, it's
a combination of buttons pressed, glass breaking, pack openings. essentially
every soundbite we have instead of the games music."

Music was **completely absent** — not corrupted. The player heard SFX only,
which is why the cycling parade of sounds was the entire soundtrack.

## The defect

`audio_load_ogg_from_archive()` opened a *streaming* zip entry
(`archive_open_stream`) and handed libvorbisfile the streaming callbacks.
Every music track then failed to open:

- libvorbisfile probes any datasource with `seek(0, SEEK_CUR)` before reading,
  and treats a failed seek as fatal → `OV_EINVAL` (-132). `zip_fseek` on a
  decompressing zip entry cannot do a relative `SEEK_CUR`, so the probe failed.
- With the probe patched out, the header search seeks forward and lands wrong
  → `OV_HOLE` (-128).

Measured: `FIRSTREAD ogg=0 ch=-1 rate=-1 tell=-131` — `ov_info()` returning
`-1` for channels and rate is a handle that never opened.

Two things hid it:

1. **`ov_open_callbacks`' return value was discarded.** A failed open left a
   half-built `OggVorbis_File` in the slot, and the slot id was still returned
   as a loaded track.
2. `main.c`'s guard is `audio_music_track_loaded()` → `id >= 0`. The slot id
   *is* >= 0 even though the open failed, so the "music failed to load" path
   never fired.

`audio_update()` then decoded the broken handle to 4096 bytes of zero, every
frame, forever. Confirmed by dumping the ring: `pcm1 ogg=0 mn=0 mx=0 mean=0` —
digital silence.

## Change

`src/audio.c` — load music the way SFX already does, and **check the result**:

- whole file into `malloc` via `archive_load_file_entry`
- the in-memory `audio_ogg_callback_*` callbacks, `ibytes = 0`
- `memset(&callbacks, 0, sizeof(callbacks))` before assigning members
- `ov_open_callbacks` return value checked; on failure free, clear the slot,
  log `ogg_open_failed`, return -1

A track is 2.5–2.9 MB and only one plays at a time
(`audio_set_music_context` stops the previous), so the memory is affordable.
`audio_destroy_ogg` already frees `file_ptr`.

## Why this path

The SFX loader has always done exactly this and all 31 SFX open fine. This is
not a new mechanism — it is the proven one, applied to the path that had no
working precedent.

Rejected alternatives, both measured and reverted:

- **Looping the short read** (`zip_fread` can return short; `archive.c:121`
  says so). Logged zero short reads — `zip_fread` returned full 2048-byte
  reads. Theory disproved by measurement, not argument.
- **Passing an exact `ibytes`** from `archive_get_file_entry_size` to bound
  the header search. The size was right (2938742) and it still failed.
- **Translating `SEEK_CUR` to absolute in `archive_stream_seek`.** Made it
  worse: `zip_ftell` returns the *compressed* offset, so the translated seek
  landed past the data and reads returned `got=0`.

## Verification

Headless PPSSPP, clean build with no diagnostics compiled in:

- `ogg_open_failed` count: **0** (was 5)
- init reaches `audio_init_music_contexts` then `audio_load_sfx` — the latter
  only runs if the music-load guard passed
- PCM dump of the live ring: `zc=534 mn=-5761 mx=4444 mean=6` — hundreds of
  zero-crossings and a real amplitude range, i.e. a waveform, not silence
- `ov_info` reports `ch=2 rate=44100`
- reproduced across independent boots
- host `make all`: EXIT=0

## The cycling SFX is a SEPARATE defect

The same player report describes soundbites cycling. That is **not** this bug
— it is phantom input, tracked separately:

with no controller connected, the pad reports `0x20` (UP), `0x80` (DOWN),
`0x40` (LEFT), `0x10` (RIGHT) and `0x4000` (TRIANGLE) cycling frame to frame
while `g_last_pad.Buttons` stays `00000000`. `input_was_button_pressed()`
therefore sees a fresh edge every frame and the UI fires SFX at frame rate.

Seeding the pad buffer to rest in `hal_pad_init` reduced triggers 21 → 15 but
did not fix it, and the bits persist with `last` still zero, so they arrive
from the pad read rather than the analog→dpad injection. Left unfixed here
deliberately — an unjustified input change does not belong in a proven audio
fix. See the follow-up issue.

Refs: #1823 (SFX saturating clip, merged `7faaa791`), #1063 (real-hardware
audio pass).
