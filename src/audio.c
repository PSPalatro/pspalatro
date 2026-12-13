#include "global.h"
#include "hal/hal_audio.h"
#include "hal/hal_rtc.h"
#include "debug_log.h"
#include "sfx_emitter.h" // #1964 — the emitter-label format, shared with its host test

#include <vorbis/vorbisfile.h>

// PSP-110: Double ring buffer to 16 chunks (≈370 ms at 44.1 kHz) so
// audio_update() decodes less frequently — the main-thread decode cost
// drops proportionally.  16 × 4096 = 64 KB .bss (negligible on 32 MB).
#define AUDIO_BUFFER_CHUNKS 16
#define AUDIO_BUFFER_SIZE 4096

// The audiolib's callback argument is a FRAME count, not a byte count
// (pspaudiolib.h: PSP_NUM_AUDIO_SAMPLES = 1024, "a frame being 1 sample for
// mono, 2 samples for stereo etc."; confirmed against the shipped
// libpspaudiolib.a — AudioChannelThread loads `li a1,1024` and calls
// `callback(buf, 1024, pdata)`, with the buffer byte-strided in 4096-byte
// double-buffered slots and the no-callback path memsetting 4096).  Our chunks
// are 16-bit stereo, so 4 bytes/frame: one chunk is exactly one audiolib buffer
// (4096 B = 1024 frames = 23.2 ms @ 44.1 kHz), which is the observed 43 Hz
// callback rate.
#define AUDIO_BYTES_PER_FRAME 4
#define AUDIO_EXPECTED_FRAMES (AUDIO_BUFFER_SIZE / AUDIO_BYTES_PER_FRAME)

// SFX decode chunk size for loading
#define SFX_DECODE_CHUNK 4096

struct audio_buffer_data {
    // 16-bit stereo samples; the type carries the 2-byte alignment the mixer
    // needs, instead of a char[] the casts had to assume was aligned (#2726).
    int16_t data[AUDIO_BUFFER_SIZE / sizeof(int16_t)];
};

struct audio_buffer {
    struct audio_buffer_data chunks[AUDIO_BUFFER_CHUNKS];
    int read_pos;
    int write_pos;
    int written;

    int ogg_id;

    float speed;
    int src_buffer_size;
};

volatile struct audio_buffer g_audio_buffer;

#define MAX_OGG_FILES 10

struct OggFile {
    bool in_use;
    char *cur_ptr;
    char *file_ptr;
    size_t file_size;

    ArchiveStream *stream; // non-NULL = streaming from archive (music)
    OggVorbis_File vorbis_file;
} g_ogg_files[MAX_OGG_FILES];

// ─── Music Context ────────────────────────────────────────────

// Slots for each music context.  -1 = not loaded.
static int g_music_tracks[MUSIC_CONTEXT_COUNT];
static enum MusicContext g_current_music_ctx = MUSIC_NONE;

void audio_init_music_contexts(void) {
    for (int i = 0; i < MUSIC_CONTEXT_COUNT; i++)
        g_music_tracks[i] = -1;

    g_music_tracks[MUSIC_MENU] = audio_load_ogg_from_archive("resources/sounds/music1.ogg");
    g_music_tracks[MUSIC_BLIND] = audio_load_ogg_from_archive("resources/sounds/music2.ogg");
    g_music_tracks[MUSIC_SHOP] = audio_load_ogg_from_archive("resources/sounds/music3.ogg");
    g_music_tracks[MUSIC_GAME_OVER] = audio_load_ogg_from_archive("resources/sounds/music4.ogg");
    g_music_tracks[MUSIC_BOSS] = audio_load_ogg_from_archive("resources/sounds/music5.ogg");
}

void audio_set_music_context(enum MusicContext ctx) {
    if (ctx == g_current_music_ctx)
        return;
    if (ctx < 0 || ctx >= MUSIC_CONTEXT_COUNT)
        return;

    int ogg_id = g_music_tracks[ctx];
    if (ogg_id < 0) {
        // #2817: NO fallback to the menu track. Substituting it meant stopping and
        // re-entering the OggVorbis_File that was ALREADY decoding, without a
        // rewind — heard as a jump/crackle at a context switch, and on hardware it
        // killed the game at the first shop entry (debug log: the run ends on the
        // frame whose stage becomes SHOP, after a 69 ms audio stall). The host
        // suites cannot see this: they have no audio thread.
        //
        // A missing track is silence, and the failure is logged where it can be
        // seen. audio_load_ogg_from_archive() returns -1 silently from its archive
        // NULL arm, so this is the only trace a failed load leaves.
        debug_log_event(DBG_CAT_AUDIO, DBG_LVL_WARN, "music_missing", "ctx_i", (int)ctx, NULL);
        return;
    }

    audio_stop();
    audio_play_ogg(ogg_id, 1.0f);
    g_current_music_ctx = ctx;
}

void audio_destroy_music_contexts(void) {
    for (int i = 0; i < MUSIC_CONTEXT_COUNT; i++) {
        if (g_music_tracks[i] >= 0)
            audio_destroy_ogg(g_music_tracks[i]);
        g_music_tracks[i] = -1;
    }
    g_current_music_ctx = MUSIC_NONE;
}

bool audio_music_track_loaded(enum MusicContext ctx) {
    return (ctx >= 0 && ctx < MUSIC_CONTEXT_COUNT && g_music_tracks[ctx] >= 0);
}

// ─── SFX state ───────────────────────────────────────────────
struct SfxSample g_sfx_samples[MAX_SFX_TYPES];
struct SfxSource g_sfx_sources[MAX_SFX_SOURCES];

// #2817: the mix has no headroom to give. At the shipped defaults (master and
// music volume both 10) gain_i is 32768, so music passes at unity and any SFX
// sums past full scale into the hard clip. These two counters name which fault a
// crackle is — clipping or starvation — without changing how anything sounds.
// `clip` is written on the mixer side of the ring, `empty_run` on the consumer.
static volatile int g_audio_clip_samples;  // samples that hit a rail since the last report
static volatile int g_audio_empty_run;     // consecutive callbacks that found nothing to play
static volatile int g_audio_empty_run_max; // worst run since the last report

void audio_callback(void *buf, unsigned int length, void *userdata) {
    // #1074 / t_ce29982b: `length` is the audiolib's frame count (1024), not a
    // byte count, so the bytes to fill are length * AUDIO_BYTES_PER_FRAME —
    // 4096, exactly one ring chunk and one audiolib buffer (1024 frames of
    // 16-bit stereo).  Clamping to the chunk is safe under either unit reading:
    // a byte count (4096) clamps straight back to the chunk rather than
    // overrunning the caller's buffer.
    unsigned int copy_len = length * AUDIO_BYTES_PER_FRAME;
    if (copy_len > AUDIO_BUFFER_SIZE)
        copy_len = AUDIO_BUFFER_SIZE;

    // One line per distinct observed length, not one per callback: the old
    // mismatch clause was true on every call, so the diagnostic ran 43×/s and
    // cost 11.5 % of the -O0 audio-ON profile (t_ce29982b).
    static unsigned int logged_length = 0;
    if (length != logged_length) {
        int level = (length == AUDIO_EXPECTED_FRAMES) ? DBG_LVL_INFO : DBG_LVL_WARN;
        debug_log_event(DBG_CAT_AUDIO, level, "audio_callback_len", "length_i", (int)length, "expected_i",
                        AUDIO_EXPECTED_FRAMES, NULL);
        logged_length = length;
    }

    // No more gated behind ogg_id — SFX can play without music.
    if (g_audio_buffer.written > 0) {
        if (g_audio_empty_run > 0) {
            if (g_audio_empty_run > g_audio_empty_run_max)
                g_audio_empty_run_max = g_audio_empty_run;
            g_audio_empty_run = 0;
        }
#ifndef HOST_TEST
        // Invalidate dcache so we read the latest PCM data written by main thread
        sceKernelDcacheInvalidateRange((const void *)g_audio_buffer.chunks[g_audio_buffer.read_pos].data,
                                       AUDIO_BUFFER_SIZE);
#endif
        memcpy((void *)buf, (void *)(g_audio_buffer.chunks[g_audio_buffer.read_pos].data), copy_len);
        g_audio_buffer.read_pos = (g_audio_buffer.read_pos + 1) % AUDIO_BUFFER_CHUNKS;
        g_audio_buffer.written--;
    } else {
        memset(buf, 0, copy_len);
        g_debug_info.audio_wait_read++;
        // #2817: only a run with a track EXPECTED is starvation. With #2826's
        // removal of the fallback most contexts have no track at all, and the
        // callback zero-fills by design — counting that reported 641 "starved"
        // callbacks for one ordinary stretch of silence.
        if (g_audio_buffer.ogg_id >= 0)
            g_audio_empty_run++;
        else
            g_audio_empty_run = 0;
    }
}

void audio_init(void) {
    hal_audio_init();
    hal_audio_set_channel_callback(0, audio_callback, NULL);

    g_audio_buffer.ogg_id = -1;

    g_debug_info.audio_wait_read = 0;
    g_debug_info.audio_wait_write = 0;
}

void audio_set_enabled(bool enabled) {
    if (enabled)
        hal_audio_set_channel_callback(0, audio_callback, NULL);
    else
        hal_audio_stop_channel(0);
}

struct sample_t {
    short l, r;
};
// Decode-ahead temps (PSP-37/#1062): one larger ov_read pass per batch into
// batch_decode, one resample pass into batch_out, then distribute into ring
// chunks. +64 KB .bss (release .bss ≈ 1.43 MB — negligible).
// PSP-110: batch 8 chunks at once to halve decode frequency.
#define AUDIO_DECODE_BATCH 8
static int16_t batch_decode[AUDIO_DECODE_BATCH * (AUDIO_BUFFER_SIZE / sizeof(int16_t))];
static struct sample_t batch_out[AUDIO_DECODE_BATCH * (AUDIO_BUFFER_SIZE / 4)];

void audio_update(void) {
    // Refill on demand, not every frame: decode only when the buffer drops
    // below CHUNKS-3. Decode-ahead (PSP-37/#1062): refill up to
    // AUDIO_DECODE_BATCH chunks per call with ONE larger ov_read pass, ONE
    // resample pass and ONE dcache-flush set — instead of per-chunk decode +
    // resample + flush — cutting the audio-ON path's invocation overhead ~4x
    // with no audible change.
    // PSP-110: Buffer doubled to 16 chunks (≈370 ms). Decode batch doubled to
    // 8 chunks. Threshold adjusted proportionally — the buffer never drops
    // below 8 chunks ≈ 185 ms of audio, so playback cannot starve.
    // #2817: one line a second, and only when something happened — silence is a
    // measurement too, so the absence of these lines is a result.
    {
        static int _frames;
        if (++_frames >= 60) {
            _frames = 0;
            if (g_audio_clip_samples > 0)
                debug_log_event(DBG_CAT_AUDIO, DBG_LVL_WARN, "audio_clip", "samples_i", g_audio_clip_samples, NULL);
            if (g_audio_empty_run_max > 0)
                debug_log_event(DBG_CAT_AUDIO, DBG_LVL_WARN, "audio_underrun", "run_i", g_audio_empty_run_max, NULL);
            g_audio_clip_samples = 0;
            g_audio_empty_run_max = 0;
        }
    }
    if (g_audio_buffer.written < AUDIO_BUFFER_CHUNKS - 8) {
        const int size = (AUDIO_BUFFER_SIZE / 4); // samples per chunk
        int batch = AUDIO_BUFFER_CHUNKS - 1 - g_audio_buffer.written;
        if (batch > AUDIO_DECODE_BATCH)
            batch = AUDIO_DECODE_BATCH;
        if (batch < 1)
            batch = 1;

        // ─── Decode the whole batch in one pass ───
        if (g_audio_buffer.ogg_id > -1) {
            int current_section;
            // cppcheck-suppress variableScope
            // cppcheck-suppress unreadVariable
            long ret = 0, total = 0;
            char *buf_ptr = (char *)batch_decode;
            int ov_loop_count = 0;
            // ponytail: track if we seeked — double-EOF means file has no data
            bool ov_seeked = false;
            uint64_t ov_start = 0, ov_end = 0;
            const int decode_target = batch * g_audio_buffer.src_buffer_size;
            hal_rtc_get_tick(&ov_start);
            // ponytail: guard against infinite loop if ov_read returns 0 (EOF)
            // and ov_pcm_seek fails silently — check seek return, bail on failure.
            while (total < decode_target) {
                ret = ov_read(&(g_ogg_files[g_audio_buffer.ogg_id].vorbis_file), buf_ptr, decode_target - total, 0, 2,
                              1, &current_section);
                ov_loop_count++;
                // ponytail: >100 iterations is pathological — fill silence and bail
                if (ov_loop_count > 100) {
                    memset(buf_ptr, 0, (size_t)(decode_target - total));
                    total = decode_target;
                    break;
                }
                if (ret == 0) {
                    // ponytail: double-EOF after successful seek = file has no audio data
                    if (ov_seeked) {
                        memset(buf_ptr, 0, (size_t)(decode_target - total));
                        total = decode_target;
                        break;
                    }
                    int seek_ret = ov_pcm_seek(&(g_ogg_files[g_audio_buffer.ogg_id].vorbis_file), 0);
                    if (seek_ret != 0) {
                        // ponytail: seek failed, fill remainder with silence and bail
                        memset(buf_ptr, 0, (size_t)(decode_target - total));
                        total = decode_target;
                        break;
                    }
                    ov_seeked = true;
                    continue;
                }
                ov_seeked = false; // got real data, reset
                if (ret < 0) {
                    // ponytail: OGG decode error (hole in data, bad CRC, etc) — fill silence
                    memset(buf_ptr, 0, (size_t)(decode_target - total));
                    total = decode_target;
                    break;
                }
                total += ret;
                buf_ptr += ret;
            }
            hal_rtc_get_tick(&ov_end);
            if (ov_loop_count > 100) {
                debug_log_event(DBG_CAT_AUDIO, 2, "ov_read_loop", "count_i", ov_loop_count, "total_i", (int)total,
                                "us_i", (int)((ov_end - ov_start) / 1000), NULL);
            }

            // ─── Resample once for the whole batch ───
            // Per-chunk src base: chunk c consumes its own `size` decoded
            // samples (identical to the previous per-chunk decode semantics).
            // PSP-110: Use 16.16 fixed-point for source index to avoid
            // per-sample roundf() (software FPU on MIPS R4000).  The gain
            // pre-multiply uses 64-bit arithmetic: gain_i ≤ 32768 and
            // input samples are ±32 767, so the intermediate is safe but
            // long long prevents any edge-case truncation.
            struct sample_t *src = (struct sample_t *)batch_decode;
            const int speed_fp = (int)(g_audio_buffer.speed * 65536.0f + 0.5f);
            // Pre-multiply gain: (vol * master / 100) as fixed 1.15
            // so a single integer multiply replaces two floats per sample.
            // Both vol and master are 0-10 (steppers + CLAMP on load), so
            // their product divided by 100 gives a 0.0-1.0 multiplier,
            // scaled to 32768.
            const int gain_i =
                (int)((float)g_settings.music_volume * (float)g_settings.master_volume / 100.0f * 32768.0f + 0.5f);
            for (int c = 0; c < batch; c++) {
                struct sample_t *dst = &batch_out[c * size];
                int i_src_fp = 0; // 16.16 fixed-point source index
                for (int i = 0; i < size; i++) {
                    int index = i_src_fp >> 16;
                    // Clamp to valid range — speed > 1 can overshoot at end
                    if (index >= size)
                        index = size - 1;
                    int l = (int)src[c * size + index].l;
                    int r = (int)src[c * size + index].r;
                    // Use 64-bit multiply for safety.
                    dst[i].l = (short)(((long long)l * gain_i) >> 15);
                    dst[i].r = (short)(((long long)r * gain_i) >> 15);
                    i_src_fp += speed_fp;
                }
            }
        } else {
            // No music playing — silence the whole batch,
            // SFX will be mixed in below.
            memset(batch_out, 0, sizeof(struct sample_t) * (size_t)size * (size_t)batch);
        }

        // ─── Distribute into ring chunks + mix SFX per chunk ───
        for (int c = 0; c < batch; c++) {
            struct sample_t *dst = (struct sample_t *)g_audio_buffer.chunks[g_audio_buffer.write_pos].data;
            memcpy(dst, &batch_out[c * size], AUDIO_BUFFER_SIZE);

            // ─── Mix active SFX voices into the output buffer ───
            // SFX mix is unconditional — works with or without music (#341).
            // PSP-110: Use 16.16 fixed-point for SFX position to avoid
            // per-sample float math on MIPS R4000.
            if (g_settings.sfx_volume > 0 && g_settings.master_volume > 0) {
                // Both sfx_volume and master_volume are 0-10 (steppers +
                // CLAMP on load). Divide by 100 to get a 0.0-1.0 combined
                // multiplier.
                float sfx_global_vol = (float)g_settings.sfx_volume * (float)g_settings.master_volume / 100.0f;
                for (int s = 0; s < MAX_SFX_SOURCES; s++) {
                    struct SfxSource *sfx = &g_sfx_sources[s];
                    if (!sfx->playing)
                        continue;

                    struct SfxSample *sample = &g_sfx_samples[sfx->sfx_id];
                    if (!sample->loaded || !sample->samples) {
                        sfx->playing = false;
                        continue;
                    }

                    // Pre-compute volume as fixed 1.15 for integer mix.
                    // Use 64-bit multiply in the inner loop for safety.
                    int vol_fp = (int)(sfx->volume * sfx_global_vol * 32768.0f + 0.5f);
                    // SFX resample step in 16.16 fixed-point, scaled by the
                    // voice's pitch (#1485) — shared with the host tests.
                    int sfx_step_fp = audio_sfx_step_fp(sample->sample_rate, sfx->pitch);
                    long long sfx_pos_fp = audio_sfx_pos_fp(sfx->read_pos);

                    for (int i = 0; i < size; i++) {
                        int si = audio_sfx_pos_samples(sfx_pos_fp);
                        if (si >= sample->num_samples)
                            break;

                        short sval = sample->samples[si];

                        // Mix mono SFX into both L/R channels.
                        // Use 64-bit multiply for safety.
                        long long sfx_l = ((long long)sval * vol_fp) >> 15;
                        int mixed_l = (int)dst[i].l + (int)sfx_l;
                        long long sfx_r = ((long long)sval * vol_fp) >> 15;
                        int mixed_r = (int)dst[i].r + (int)sfx_r;
                        if (mixed_l > 32767 || mixed_l < -32768 || mixed_r > 32767 || mixed_r < -32768)
                            g_audio_clip_samples++;

                        // #1823: saturate, do not boost. The cubic "soft clip"
                        // this replaced was unity at 0 and 1 but inflated
                        // everything between (1.375x at half scale), so the
                        // first sample past its 16384 knee jumped to 22528 —
                        // an 18.8%-of-full-scale step between adjacent samples.
                        // Running it per voice also compounded: voice N+1 read
                        // the sample voice N had already boosted. A real clip
                        // leaves in-range samples bit-identical and only
                        // touches genuine overflow.
                        dst[i].l = audio_mix_clip(mixed_l);
                        dst[i].r = audio_mix_clip(mixed_r);

                        sfx_pos_fp += sfx_step_fp;
                    }

                    sfx->read_pos = audio_sfx_pos_samples(sfx_pos_fp);

                    // Stop if finished
                    if (sfx->read_pos >= sample->num_samples) {
                        sfx->playing = false;
                        sfx->sfx_id = -1;
                        sfx->read_pos = 0;
                    }
                }
            }

#ifndef HOST_TEST
            // Flush dcache so the interrupt callback sees the PCM data we just wrote (#342)
            sceKernelDcacheWritebackInvalidateRange((const void *)g_audio_buffer.chunks[g_audio_buffer.write_pos].data,
                                                    AUDIO_BUFFER_SIZE);
#endif

            g_audio_buffer.write_pos = (g_audio_buffer.write_pos + 1) % AUDIO_BUFFER_CHUNKS;
            g_audio_buffer.written++;
        }
    } else {
        g_debug_info.audio_wait_write++;
    }
}

void audio_end(void) {
    hal_audio_end();
}

size_t audio_ogg_callback_read_ogg(void *dst, size_t size1, size_t size2, void *fh) {
    struct OggFile *of = (struct OggFile *)(fh);
    size_t len = size1 * size2;

    // #2063: this is the only place cur_ptr is dereferenced, so it is the place
    // that has to be safe for EVERY caller. It used to trust cur_ptr:
    //
    //   if ( of->cur_ptr + len > of->file_ptr + of->file_size )
    //       len = of->file_ptr + of->file_size - of->cur_ptr;
    //
    // Two things go wrong when cur_ptr is out of range. Forming
    // `cur_ptr + len` is already undefined behaviour once cur_ptr is past the
    // end, so the very comparison meant to catch the overflow performs it. And
    // the subtraction on the next line is negative, assigned to a size_t it
    // wraps to near SIZE_MAX, and the memcpy runs off the allocation -- a fault
    // in the middle of a decode, not a graceful short read.
    //
    // audio_ogg_callback_seek_ogg clamps, so a seek cannot leave cur_ptr out of
    // range. But that makes the read's safety depend on every OTHER writer
    // keeping the invariant: fh is an opaque void* the decoder holds, cur_ptr
    // is a plain writable field, and of->cur_ptr = (char*)ogg_data in both
    // loaders is a direct assignment. The function that does the memcpy is the
    // one that has to be robust, so bound the position here too.
    //
    // Clamping rather than refusing: a read from a position past the end
    // returns 0 (EOF), which is what the decoder already handles, and a
    // position before the start is pulled to file_ptr so the subtraction below
    // is non-negative by construction. Comparing the REMAINING bytes against
    // len also avoids forming cur_ptr + len at all.
    //
    // A slot that was never loaded, or was released, has file_ptr == NULL and
    // file_size == 0. Forming `file_ptr + file_size` on that is "applying zero
    // offset to null pointer" — real UB, reported by UBSan at this line, and the
    // host suite reaches it through a destroyed slot (test_audio_ogg_bounds).
    // Bail before any pointer arithmetic so the empty case never reaches it.
    if (of->file_ptr == NULL || of->file_size == 0) {
        return 0;
    }
    char *const end = of->file_ptr + of->file_size;

    if (of->cur_ptr < of->file_ptr) {
        of->cur_ptr = of->file_ptr;
    } else if (of->cur_ptr > end) {
        of->cur_ptr = end;
    }

    size_t remaining = (size_t)(end - of->cur_ptr);
    if (len > remaining) {
        len = remaining;
    }

    // A zero-length read is a legal call the decoder makes, and it can arrive
    // with dst == NULL — test_audio_ogg_bounds.c:220 does exactly that to keep
    // the call shaped like the decoder's. memcpy(NULL, p, 0) is undefined by the
    // standard even though every real implementation no-ops it, and UBSan says
    // so: "null pointer passed as argument 1, which is declared to never be
    // null" at this line. Return before forming the call rather than after.
    if (len == 0) {
        return 0;
    }

    memcpy(dst, of->cur_ptr, len);
    of->cur_ptr += len;
    return len;
}

int audio_ogg_callback_seek_ogg(void *fh, ogg_int64_t to, int type) {
    struct OggFile *of = (struct OggFile *)(fh);

    switch (type) {
    case SEEK_CUR:
        of->cur_ptr += to;
        break;
    case SEEK_END:
        of->cur_ptr = of->file_ptr + of->file_size - to;
        break;
    case SEEK_SET:
        of->cur_ptr = of->file_ptr + to;
        break;
    default:
        return -1;
    }
    if (of->cur_ptr < of->file_ptr) {
        of->cur_ptr = of->file_ptr;
        return -1;
    }
    if (of->cur_ptr > of->file_ptr + of->file_size) {
        of->cur_ptr = of->file_ptr + of->file_size;
        return -1;
    }
    return 0;
}

int audio_ogg_callback_close_ogg(void *fh) {
    return 0;
}

long audio_ogg_callback_tell_ogg(void *fh) {
    struct OggFile *of = (struct OggFile *)(fh);
    return (of->cur_ptr - of->file_ptr);
}

// Find a free OGG file slot, or -1 if full.
static int audio_find_ogg_slot(void) {
    for (int i = 0; i < MAX_OGG_FILES; i++)
        if (!g_ogg_files[i].in_use)
            return i;
    return -1;
}

int audio_load_ogg_from_archive(char *filename) {
    int slot = audio_find_ogg_slot();
    if (slot < 0)
        return -1;

    // #1825: this used to open a *streaming* archive entry and hand
    // libvorbisfile the streaming callbacks. Every music track then failed
    // to open:
    //
    //   - libvorbisfile probes any datasource with seek(0, SEEK_CUR) before
    //     reading, and treats a failed seek as fatal -> OV_EINVAL (-132).
    //     zip_fseek on a decompressing zip entry stream cannot do a relative
    //     SEEK_CUR, so the probe always failed.
    //   - with the probe patched out, the header search then seeks forward
    //     and lands wrong -> OV_HOLE (-128).
    //
    // Music was therefore SILENT: audio_update() decoded a broken handle to
    // 4096 bytes of zero, and the player heard only SFX.
    //
    // The SFX loader below already does this the other way -- whole file
    // into malloc, in-memory callbacks, ibytes=0 -- and all 31 SFX open
    // fine. Use that same proven path. A track is 2.5-2.9 MB and only one
    // plays at a time (audio_set_music_context stops the previous), so the
    // memory is affordable; audio_destroy_ogg already frees file_ptr.
    size_t file_size = 0;
    uint8_t *ogg_data = archive_load_file_entry(filename, &file_size);
    if (!ogg_data || file_size == 0) {
        if (ogg_data)
            free(ogg_data);
        g_ogg_files[slot].in_use = false;
        return -1;
    }

    g_ogg_files[slot].file_ptr = (char *)ogg_data;
    g_ogg_files[slot].cur_ptr = (char *)ogg_data;
    g_ogg_files[slot].file_size = file_size;
    g_ogg_files[slot].in_use = true;

    ov_callbacks callbacks;
    memset(&callbacks, 0, sizeof(callbacks));
    callbacks.read_func = audio_ogg_callback_read_ogg;
    callbacks.seek_func = audio_ogg_callback_seek_ogg;
    callbacks.close_func = audio_ogg_callback_close_ogg;
    callbacks.tell_func = audio_ogg_callback_tell_ogg;

    // #1825: this return value was DISCARDED. A failed open left a
    // half-built OggVorbis_File in the slot and still reported the slot id as
    // a loaded track, so main.c's guard (id >= 0) never fired and the
    // failure stayed invisible. The SFX path below already checks it.
    int ov_ret = ov_open_callbacks((void *)&(g_ogg_files[slot]), &(g_ogg_files[slot].vorbis_file), NULL, 0, callbacks);
    if (ov_ret != 0) {
        debug_log_event(DBG_CAT_AUDIO, DBG_LVL_WARN, "ogg_open_failed", "file_s", filename, "err_i", ov_ret, NULL);
        free(g_ogg_files[slot].file_ptr);
        g_ogg_files[slot].file_ptr = NULL;
        g_ogg_files[slot].cur_ptr = NULL;
        g_ogg_files[slot].file_size = 0;
        g_ogg_files[slot].in_use = false;
        return -1;
    }

#ifdef DEBUG
    {
        DEBUG_PRINTF("Ogg file \"%s\" loaded (slot %d).\n", filename, slot);

        char **ptr = ov_comment(&(g_ogg_files[slot].vorbis_file), -1)->user_comments;
        vorbis_info *vi = ov_info(&(g_ogg_files[slot].vorbis_file), -1);
        while (*ptr) {
            DEBUG_PRINTF("\t%s\n", *ptr);
            ++ptr;
        }
        DEBUG_PRINTF("\n\tBitstream is %d channel, %ldHz\n", vi->channels, vi->rate);
        DEBUG_PRINTF("\n\tDecoded length: %ld samples\n", (long)ov_pcm_total(&(g_ogg_files[slot].vorbis_file), -1));
        DEBUG_PRINTF("\tEncoded by: %s\n\n", ov_comment(&(g_ogg_files[slot].vorbis_file), -1)->vendor);
    }
#endif

    return slot;
}

// cppcheck-suppress shadowVariable - parameter intentionally shadows global
void audio_play_ogg(int ogg_id, float speed) {
    g_audio_buffer.ogg_id = ogg_id;
    g_audio_buffer.read_pos = 0;
    g_audio_buffer.write_pos = 0;
    g_audio_buffer.written = 0;
    g_audio_buffer.speed = (speed > 1.0f ? 1.0f : (speed <= 0.0f ? 1.0f : speed));
    if (g_audio_buffer.speed == 1.0f) {
        g_audio_buffer.src_buffer_size = AUDIO_BUFFER_SIZE;
    } else {
        g_audio_buffer.src_buffer_size = (int)((float)(AUDIO_BUFFER_SIZE / 4) * (float)g_audio_buffer.speed) * 4;
    }
}

void audio_stop(void) {
    g_audio_buffer.ogg_id = -1;
    g_audio_buffer.read_pos = 0;
    g_audio_buffer.write_pos = 0;
    g_audio_buffer.written = 0;
}

// cppcheck-suppress shadowVariable - parameter intentionally shadows global
void audio_destroy_ogg(int ogg_id) {
    // #2069: the one place with no guard of its own. Every other entry point
    // either takes a validated id from audio_find_ogg_slot() or comes from the
    // loader table, so today the argument cannot be out of range — but that makes
    // the CALLER the gate, and the discipline is invisible from outside the file.
    // Bound it here so the function is safe to call directly. MAX_OGG_FILES is
    // the real capacity of g_ogg_files[], not an assumed one.
    if (ogg_id < 0 || ogg_id >= MAX_OGG_FILES) {
        return;
    }

    if (g_audio_buffer.ogg_id == ogg_id) {
        audio_stop();
    }

    ov_clear(&(g_ogg_files[ogg_id].vorbis_file));
    if (g_ogg_files[ogg_id].stream) {
        archive_stream_close(g_ogg_files[ogg_id].stream);
        g_ogg_files[ogg_id].stream = NULL;
    }
    if (g_ogg_files[ogg_id].file_ptr) {
        free(g_ogg_files[ogg_id].file_ptr);
        g_ogg_files[ogg_id].file_ptr = NULL;
    }
    // #2069: clear the whole slot, not half of it. This used to clear file_ptr
    // and in_use only, which left cur_ptr pointing INTO the buffer just freed
    // and file_size at its old non-zero value — so the slot described a file
    // that no longer existed. The failed-open path in
    // audio_load_ogg_from_archive (the ov_open_callbacks != 0 arm) already
    // cleared all four, and the two paths disagreed about what a released slot
    // looks like; they now agree.
    //
    // It was latent only because in_use == false stops audio_find_ogg_slot
    // handing the slot out while it is torn. That is the ONLY thing preventing
    // it, and the callbacks read exactly these fields without consulting
    // in_use: audio_ogg_callback_tell_ogg returns `cur_ptr - file_ptr`, which
    // with a freed cur_ptr and a NULL file_ptr is pointer arithmetic on a
    // dangling pointer, and audio_ogg_callback_read_ogg computes its clamp
    // from cur_ptr and file_size together. A released slot now answers 0 for
    // both, which is also what a zero-length read should report.
    g_ogg_files[ogg_id].cur_ptr = NULL;
    g_ogg_files[ogg_id].file_size = 0;
    g_ogg_files[ogg_id].in_use = false;
}

// ─── SFX Implementation ──────────────────────────────────────

// Map SfxId → archive path: audio_sfx_path() in audio_api.h, so the loader and
// the host suite walk one table and cannot drift (#1549).

void audio_load_all_sfx(void) {
    // Init all sources to unused
    for (int s = 0; s < MAX_SFX_SOURCES; s++) {
        g_sfx_sources[s].playing = false;
        g_sfx_sources[s].sfx_id = -1;
        g_sfx_sources[s].pitch = 1.0f;
    }

    // Init all samples to empty
    for (int i = 0; i < SFX_COUNT; i++) {
        g_sfx_samples[i].samples = NULL;
        g_sfx_samples[i].num_samples = 0;
        g_sfx_samples[i].loaded = false;
    }

    // Load each SFX from the archive
    for (int i = 0; i < SFX_COUNT; i++) {
        const char *path = audio_sfx_path(i);
        if (path == NULL) {
            DEBUG_PRINTF("SFX: no archive path mapped for id %d\n", i);
            continue;
        }

        size_t file_size = 0;
        uint8_t *ogg_data = archive_load_file_entry(path, &file_size);
        if (!ogg_data || file_size == 0) {
            DEBUG_PRINTF("SFX: failed to load \"%s\"\n", path);
            if (ogg_data)
                free(ogg_data);
            continue;
        }

        // Set up custom callbacks on the loaded OGG data in memory
        struct OggFile of_tmp;
        of_tmp.cur_ptr = (char *)ogg_data;
        of_tmp.file_ptr = (char *)ogg_data;
        of_tmp.file_size = file_size;
        of_tmp.in_use = true;

        OggVorbis_File *vf = malloc(sizeof(OggVorbis_File));
        if (!vf) {
            free(ogg_data);
            continue;
        }

        ov_callbacks callbacks;
        callbacks.read_func = audio_ogg_callback_read_ogg;
        callbacks.seek_func = audio_ogg_callback_seek_ogg;
        callbacks.close_func = audio_ogg_callback_close_ogg;
        callbacks.tell_func = audio_ogg_callback_tell_ogg;

        int ret = ov_open_callbacks((void *)&of_tmp, vf, NULL, 0, callbacks);
        if (ret != 0) {
            DEBUG_PRINTF("SFX: ov_open failed for \"%s\" (err=%d)\n", path, ret);
            free(vf);
            free(ogg_data);
            continue;
        }

        vorbis_info *vi = ov_info(vf, -1);
        int channels = vi->channels;
        int rate = vi->rate;

        // Read all PCM data into a dynamic buffer
        int capacity = SFX_DECODE_CHUNK;
        char *pcm_all = malloc(capacity);
        if (!pcm_all) {
            free(ogg_data);
            free(vf);
            continue;
        }
        long total_read = 0;
        int current_section;
        int hole_count = 0;

        while (1) {
            long br = ov_read(vf, pcm_all + total_read, capacity - total_read, 0, 2, 1, &current_section);
            if (br == 0)
                break; // EOF
            if (br < 0) {
                // ponytail: cap consecutive decode holes — a corrupt SFX otherwise
                // spins this loop forever, realloc-doubling the PCM buffer each pass
                if (++hole_count >= 5)
                    break;
                continue;
            }
            hole_count = 0;
            total_read += br;
            if (total_read + SFX_DECODE_CHUNK > capacity) {
                capacity *= 2;
                char *newbuf = realloc(pcm_all, capacity);
                if (!newbuf) {
                    free(pcm_all);
                    pcm_all = NULL;
                    break;
                }
                pcm_all = newbuf;
            }
        }

        ov_clear(vf);
        free(vf);
        free(ogg_data);

        if (!pcm_all || total_read == 0) {
            if (pcm_all)
                free(pcm_all);
            continue;
        }

        // Convert to mono if needed
        int total_samples = total_read / 2; // 16-bit samples (per channel if stereo)
        int mono_samples;
        short *mono;

        if (channels == 2) {
            // Average stereo to mono
            mono_samples = total_samples / 2;
            mono = malloc(mono_samples * sizeof(short));
            if (!mono) {
                free(pcm_all);
                continue;
            }
            short *stereo = (short *)(void *)pcm_all; // malloc'd: maximally aligned
            for (int j = 0; j < mono_samples; j++) {
                int sum = (int)stereo[j * 2] + (int)stereo[j * 2 + 1];
                mono[j] = (short)(sum / 2);
            }
            free(pcm_all);
        } else {
            // Already mono
            mono_samples = total_samples;
            mono = (short *)(void *)pcm_all; // malloc'd: maximally aligned; now owned as mono
            // Don't free pcm_all — it's now owned as mono
        }

        g_sfx_samples[i].samples = mono;
        g_sfx_samples[i].num_samples = mono_samples;
        g_sfx_samples[i].sample_rate = rate;
        g_sfx_samples[i].loaded = true;
        // ponytail: SFX mono buffers are never freed. audio_load_all_sfx
        // is called once at init and never again; PSP process exit reclaims
        // all memory. Intentional leak — add an unload API + refcount if
        // hot-reload of SFX ever becomes a feature.

        DEBUG_PRINTF("SFX loaded \"%s\": %d samples, %dHz, %dch\n", path, mono_samples, rate, channels);
    }
}

void audio_play_sfx(int sfx_id, float volume) {
    // #1829/#1964: the address is read HERE, in the frame that has it, and handed
    // down. The previous revision read it inside audio_play_sfx_pitched, one
    // frame too deep — and because this wrapper's call is a tail call, "one
    // frame too deep" there is the wrapper's own return address, identical for
    // all 158 direct call sites. The reasoning is in src/sfx_emitter.h; the short
    // version is that the log looked like evidence and was not.
    //
    // Unconditional rather than DEBUG_PRINTF: the loop was reported from a player
    // build, and DEBUG_PRINTF compiles to ((void)0) without -DDEBUG.
    char emitter[16];
    SFX_EMITTER_LABEL(emitter);
    audio_play_sfx_pitched_from(sfx_id, volume, 1.0f, emitter);
}

// #1485: pitch (playback-rate multiplier) — the reference's
// play_sound(sound, per, vol) `per` argument (misc_functions.lua:720). The
// mixer already resamples every voice (sample_rate/44100), so this is a
// multiply on the rate rather than a second mixer path.
//
// #1964: a DIRECT caller of this entry point is not behind the wrapper, so its
// own return address is genuinely its own emitter — and it reads it here, in its
// own frame, for the same reason the wrapper does.
void audio_play_sfx_pitched(int sfx_id, float volume, float pitch) {
    char emitter[16];
    SFX_EMITTER_LABEL(emitter);
    audio_play_sfx_pitched_from(sfx_id, volume, pitch, emitter);
}

// #1964: shared body. `emitter` is prepared by whichever entry point the play came
// through; both public entry points can supply a real one, so no path logs a
// placeholder.
void audio_play_sfx_pitched_from(int sfx_id, float volume, float pitch, const char *emitter) {
    sfx_emitter_log(sfx_id, emitter);
    if (!g_settings.audio || g_settings.sfx_volume <= 0)
        return;
    if (!(pitch > 0.0f))
        pitch = 1.0f; // also catches NaN
    if (pitch < 0.25f)
        pitch = 0.25f;
    if (pitch > 4.0f)
        pitch = 4.0f;
    if (sfx_id < 0 || sfx_id >= SFX_COUNT)
        return;
    if (!g_sfx_samples[sfx_id].loaded)
        return;

    // Find a free source slot
    int slot = -1;
    for (int s = 0; s < MAX_SFX_SOURCES; s++) {
        if (!g_sfx_sources[s].playing) {
            slot = s;
            break;
        }
    }
    if (slot < 0) {
        // Steal lowest-volume slot instead of dropping SFX
        slot = 0;
        float min_vol = g_sfx_sources[0].volume;
        for (int s = 1; s < MAX_SFX_SOURCES; s++) {
            if (g_sfx_sources[s].volume < min_vol) {
                min_vol = g_sfx_sources[s].volume;
                slot = s;
            }
        }
        g_sfx_sources[slot].playing = false;
    }

    g_sfx_sources[slot].sfx_id = sfx_id;
    g_sfx_sources[slot].read_pos = 0;
    g_sfx_sources[slot].volume = (volume > 1.0f ? 1.0f : (volume < 0.0f ? 1.0f : volume));
    g_sfx_sources[slot].pitch = pitch;
    g_sfx_sources[slot].playing = true;
}
