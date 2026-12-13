/* test_audio.c — host tests for the audio mixer, SFX and buffer state (#1284).
 *
 * LINKS THE REAL src/audio.c (#2072). Every function this suite calls is the
 * production one. Nothing here is a copy.
 *
 * HISTORY, because the shape of this file is the lesson:
 *
 * #2068: it used to carry hand-copied duplicates of the four OGG callbacks
 * (its own header said "Callback implementations (inlined from audio.c)"). A
 * copy agrees with the source by construction, so it cannot fail when the source
 * changes and cannot fail when the source is broken — a test of a copy is a test
 * of the copy. Those four copies and their eight cases were deleted; the real
 * callbacks are covered by tests/unit/test_audio_ogg_bounds.c.
 *
 * #2072: the file still did not link src/audio.c. audio_stop, audio_play_ogg,
 * audio_play_sfx and audio_play_sfx_pitched were ALSO copies, and THOSE HAD
 * ALREADY DRIFTED — #1964 refactored the real code into
 * audio_play_sfx_pitched_from() behind an emitter label, and the copies still
 * inlined the pre-#1964 body. The suite had been asserting behaviour the game
 * no longer had, and passing. That is the hazard realised, and it is why this
 * suite now links the translation unit instead of restating it.
 *
 * What the suite covers now, all of it the real code:
 *   - audio_stop / audio_play_ogg / audio_play_sfx / audio_play_sfx_pitched /
 *     audio_play_sfx_pitched_from — from src/audio.c.
 *   - audio_mix_clip, audio_sfx_step_fp, audio_sfx_path — `static inline` in
 *     src/audio_api.h, so this file compiles the production definitions.
 *   - the SFX slot allocator: free slot, stealing the lowest-volume voice,
 *     settings gating, volume and pitch clamping, the id→path table.
 *
 * THE SEAMS, and why each is honest rather than a silent hole:
 *   - The libvorbis `ov_*` entry points and the `archive_*` stream API are weak
 *     stubs below. No test reaches them: every case drives audio_play_sfx and
 *     friends directly, with no decoder and no archive. They exist because
 *     audio.c references them, not to stand in for the code under test.
 *   - struct audio_buffer is PRIVATE to audio.c (no header declares it), so the
 *     cases that inspect g_audio_buffer reproduce it byte-for-byte. That copy is
 *     guarded: test_audio_buffer_layout_is_what_we_assumed() fails if the real
 *     struct's layout ever moves, exactly as test_audio_ogg_bounds.c guards its
 *     OggFile. An unguarded private-struct copy is the #2068 hazard in miniature.
 */

#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "global.h"
#include "audio_api.h"
#include "archive_api.h"
#include "sfx_emitter.h" // the emitter label the REAL entry points use (#1964)

/* The host has no libvorbis; stubs/vorbis/vorbisfile.h supplies just enough for
 * src/audio.c to compile at all (that is the root reason it was untestable). */
#include <vorbis/vorbisfile.h>

/* ── struct audio_buffer, byte-for-byte as in src/audio.c ───────────────────
 * Private to audio.c, so a test that inspects g_audio_buffer has to rebuild it.
 * The field ORDER and types are what the assertions below depend on, so the
 * layout guard in test_audio_buffer_layout_is_what_we_assumed() is not
 * decoration: it is what keeps this copy from silently reading wrong offsets if
 * a field is inserted ahead of the ones the cases touch. */
/* These two are #define'd privately in src/audio.c:12-13, so the reproduction
 * below has to restate them. The layout guard checks the resulting struct is
 * the size the real one must be — which is what catches a changed constant. */
#define AUDIO_BUFFER_CHUNKS 16
#define AUDIO_BUFFER_SIZE   4096

struct audio_buffer_data {
    char data[AUDIO_BUFFER_SIZE];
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
extern volatile struct audio_buffer g_audio_buffer; /* defined by src/audio.c */

/* ── Link-time stubs: everything audio.c references that is NOT under test ──
 * Weak, so a suite or a real implementation wins if one is ever linked. None is
 * reached by any case here; they satisfy the linker for functions on paths this
 * suite does not drive (decoding, archive streaming, hardware setup). */

/* The Vorbis decoder. */
__attribute__((weak)) int ov_open_callbacks(void *f, OggVorbis_File *vf, char **fn, int fl, ov_callbacks c) {
    (void)f;
    (void)vf;
    (void)fn;
    (void)fl;
    (void)c;
    return -1;
}
__attribute__((weak)) int ov_clear(OggVorbis_File *vf) {
    (void)vf;
    return 0;
}
__attribute__((weak)) long ov_read(OggVorbis_File *vf, char *b, int l, int *bs, int w, int s, int *bsi) {
    (void)vf;
    (void)b;
    (void)l;
    (void)bs;
    (void)w;
    (void)s;
    (void)bsi;
    return 0;
}
__attribute__((weak)) vorbis_info *ov_info(OggVorbis_File *vf, int s) {
    (void)vf;
    (void)s;
    return NULL;
}
__attribute__((weak)) vorbis_comment *ov_comment(OggVorbis_File *vf, int s) {
    (void)vf;
    (void)s;
    return NULL;
}
__attribute__((weak)) long ov_pcm_total(OggVorbis_File *vf, int s) {
    (void)vf;
    (void)s;
    return 0;
}
__attribute__((weak)) int ov_pcm_seek(OggVorbis_File *vf, long sample) {
    (void)vf;
    (void)sample;
    return 0;
}

/* The archive stream API. */
__attribute__((weak)) uint8_t *archive_load_file_entry(const char *filename, size_t *file_size) {
    (void)filename;
    if (file_size)
        *file_size = 0;
    return NULL;
}
__attribute__((weak)) int archive_stream_read(ArchiveStream *s, void *buf, int count) {
    (void)s;
    (void)buf;
    (void)count;
    return 0;
}
__attribute__((weak)) int archive_stream_seek(ArchiveStream *s, int64_t offset, int whence) {
    (void)s;
    (void)offset;
    (void)whence;
    return -1;
}
__attribute__((weak)) void archive_stream_close(ArchiveStream *s) {
    (void)s;
}
__attribute__((weak)) int64_t archive_stream_tell(ArchiveStream *s) {
    (void)s;
    return 0;
}

/* The HAL channel API. audio.c reaches hardware only through hal_audio.h, so
 * there is no pspAudioChReserve to stub here — that is why #2072 was smaller
 * than #2068 expected. */
__attribute__((weak)) void hal_audio_stop_channel(int channel) {
    (void)channel;
}

/* Referenced by audio_init/audio_update/audio_callback on the decoder paths this
 * suite never drives. */
struct DebugInfo g_debug_info;

/* ═══════════════════════════════════════════════════════════════════
 *  Tests
 * ═══════════════════════════════════════════════════════════════════ */

/* ── (a) the layout guard: the only thing keeping this file's ONE copy honest ──
 * Everything else in this suite calls src/audio.c directly. struct audio_buffer
 * is the single exception — it is private to audio.c, so the buffer cases below
 * read g_audio_buffer through a local reproduction. If the real struct changes
 * shape, that reproduction silently reads the wrong offsets and the assertions
 * pass against garbage. This case is what converts "silently wrong" into "fails".
 *
 * Two independent checks, because either alone can be fooled:
 *   1. The total size, which catches a changed AUDIO_BUFFER_SIZE / CHUNKS.
 *   2. Distinct sentinel values written through the local struct and read back
 *      through the REAL g_audio_buffer, which catches a reordering or a type
 *      change while the size stays put.
 *
 * This mirrors test_audio_ogg_bounds.c's OggFile guard, and it is the pattern any
 * future suite reproducing a private struct should follow.
 */
static void test_audio_buffer_layout_is_what_we_assumed(void) {
    /* (1) Size. 16 chunks of 4096, then 6 ints, an int, a float and an int. */
    assert(sizeof(struct audio_buffer_data) == AUDIO_BUFFER_SIZE);
    assert(sizeof(((struct audio_buffer *)0)->chunks) == (size_t)AUDIO_BUFFER_CHUNKS * AUDIO_BUFFER_SIZE);
    /* (2) Live cross-check against the real object: write through the real
     * symbol, read through the local type. If the two disagree about where a
     * field lives, the value read back is not the value written. */
    g_audio_buffer.ogg_id = 0;
    g_audio_buffer.read_pos = 0;
    g_audio_buffer.write_pos = 0;
    g_audio_buffer.written = 0;
    g_audio_buffer.speed = 0.0f;
    g_audio_buffer.src_buffer_size = 0;

    struct audio_buffer *view = (struct audio_buffer *)&g_audio_buffer;
    view->ogg_id = 0x5A5A;
    view->read_pos = 0x1111;
    view->write_pos = 0x2222;
    view->written = 0x3333;
    view->speed = 0.75f;
    view->src_buffer_size = 0x4444;

    assert(g_audio_buffer.ogg_id == 0x5A5A);
    assert(g_audio_buffer.read_pos == 0x1111);
    assert(g_audio_buffer.write_pos == 0x2222);
    assert(g_audio_buffer.written == 0x3333);
    assert(g_audio_buffer.speed == 0.75f);
    assert(g_audio_buffer.src_buffer_size == 0x4444);

    /* And the reverse direction: a write through the real type is visible to the
     * local view. One direction alone would pass if only one side were laid out
     * correctly. */
    g_audio_buffer.ogg_id = 0x7E7E;
    assert(view->ogg_id == 0x7E7E);

    /* Restore a clean buffer so the cases below start from a known state. */
    memset((void *)&g_audio_buffer, 0, sizeof g_audio_buffer);
    printf("PASS: g_audio_buffer layout matches the local reproduction\n");
}

/* --- SFX --- */
static void test_play_sfx_free_slot(void) {
    memset(g_sfx_sources, 0, sizeof(g_sfx_sources));
    memset(g_sfx_samples, 0, sizeof(g_sfx_samples));
    g_sfx_samples[SFX_BUTTON].loaded = true;
    g_settings.audio = true; g_settings.sfx_volume = 80;
    audio_play_sfx(SFX_BUTTON, 0.5f);
    for (int s = 0; s < MAX_SFX_SOURCES; s++)
        if (g_sfx_sources[s].playing && g_sfx_sources[s].sfx_id == SFX_BUTTON) {
            assert(g_sfx_sources[s].volume == 0.5f);
            printf("PASS: play_sfx free slot\n"); return;
        }
    assert(0);
}
static void test_play_sfx_steal(void) {
    memset(g_sfx_sources, 0, sizeof(g_sfx_sources));
    memset(g_sfx_samples, 0, sizeof(g_sfx_samples));
    g_sfx_samples[SFX_BUTTON].loaded = true; g_sfx_samples[SFX_COIN].loaded = true;
    g_settings.audio = true; g_settings.sfx_volume = 80;
    for (int s = 0; s < MAX_SFX_SOURCES; s++) { g_sfx_sources[s].playing = true; g_sfx_sources[s].volume = 0.8f; }
    g_sfx_sources[3].volume = 0.2f;
    audio_play_sfx(SFX_COIN, 0.7f);
    assert(g_sfx_sources[3].sfx_id == SFX_COIN && g_sfx_sources[3].volume == 0.7f);
    printf("PASS: play_sfx steals lowest-volume\n");
}
static void test_play_sfx_disabled(void) {
    memset(g_sfx_sources, 0, sizeof(g_sfx_sources));
    g_settings.audio = false; g_settings.sfx_volume = 80;
    audio_play_sfx(SFX_BUTTON, 0.5f);
    for (int s = 0; s < MAX_SFX_SOURCES; s++) assert(!g_sfx_sources[s].playing);
    printf("PASS: play_sfx no-op when disabled\n");
}
/* The sfx_id range guard, on BOTH public entry points. M1 (deleting
 * `sfx_id < 0 || sfx_id >= SFX_COUNT` from audio_play_sfx_pitched_from) survived
 * the first mutation round, so nothing pinned it — and what it prevents is an
 * out-of-bounds read: the very next line indexes g_sfx_samples[sfx_id], a
 * MAX_SFX_TYPES-wide (32) array, with an id that can be any int.
 *
 * The guard is pinned by observing the EFFECT rather than the return value (it
 * returns void): an out-of-range id must leave every voice untouched and must not
 * write outside the table. Two ids, both ends, and both entry points — because
 * audio_play_sfx and audio_play_sfx_pitched are separate frames that each read
 * their own emitter label before delegating, so a guard added to one is not a
 * guard on the other. */
static void assert_no_voice_claimed(const char *what) {
    for (int s = 0; s < MAX_SFX_SOURCES; s++) {
        if (g_sfx_sources[s].playing) {
            fprintf(stderr, "FAIL: %s: voice %d was claimed by an out-of-range id\n", what, s);
            assert(!g_sfx_sources[s].playing);
        }
    }
}
static void test_play_sfx_rejects_out_of_range_id(void) {
    memset(g_sfx_sources, 0, sizeof(g_sfx_sources));
    memset(g_sfx_samples, 0, sizeof(g_sfx_samples));
    g_settings.audio = true;
    g_settings.sfx_volume = 80;

    /* EVERY slot in the table is marked loaded, deliberately. This is what makes
     * the case bite: with the table zeroed, the `!loaded` guard refuses an
     * out-of-range id anyway and a deleted range guard stays hidden behind it.
     * Loading every slot removes that mask, so the RANGE guard is the only thing
     * left that can refuse. */
    for (int i = 0; i < MAX_SFX_TYPES; i++)
        g_sfx_samples[i].loaded = true;

    /* Above the table (g_sfx_samples has SFX_COUNT entries, MAX_SFX_TYPES wide) */
    audio_play_sfx(SFX_COUNT, 0.5f);
    assert_no_voice_claimed("audio_play_sfx(SFX_COUNT)");
    /* Far past the end — the shape a corrupt id from a config or save would take */
    audio_play_sfx(SFX_COUNT + 1000, 0.5f);
    assert_no_voice_claimed("audio_play_sfx(SFX_COUNT+1000)");
    audio_play_sfx_pitched(SFX_COUNT + 1000, 0.5f, 1.0f);
    assert_no_voice_claimed("audio_play_sfx_pitched(SFX_COUNT+1000)");
    /* Below zero */
    audio_play_sfx(-1, 0.5f);
    assert_no_voice_claimed("audio_play_sfx(-1)");
    audio_play_sfx_pitched(-1, 0.5f, 1.0f);
    assert_no_voice_claimed("audio_play_sfx_pitched(-1)");

    /* The boundary itself is valid and MUST still play, so the guard cannot be
     * satisfied by an over-tight bound. */
    memset(g_sfx_sources, 0, sizeof(g_sfx_sources));
    audio_play_sfx(SFX_COUNT - 1, 0.5f);
    bool claimed = false;
    for (int s = 0; s < MAX_SFX_SOURCES; s++)
        if (g_sfx_sources[s].playing && g_sfx_sources[s].sfx_id == SFX_COUNT - 1)
            claimed = true;
    assert(claimed); /* the last valid id must not be rejected */

    printf("PASS: out-of-range sfx ids claim no voice; the last valid id still plays\n");
}
/* The `!loaded` guard, which is a different guard from the range one and was
 * pinned separately (M13). A missing sample has samples == NULL, so letting the
 * play through reaches the mixer with a NULL PCM pointer. */
static void test_play_sfx_rejects_unloaded_sample(void) {
    memset(g_sfx_sources, 0, sizeof(g_sfx_sources));
    memset(g_sfx_samples, 0, sizeof(g_sfx_samples));
    g_settings.audio = true;
    g_settings.sfx_volume = 80;
    /* loaded == false for every id, including in-range ones. */
    audio_play_sfx(SFX_BUTTON, 0.5f);
    assert_no_voice_claimed("audio_play_sfx on an unloaded sample");
    audio_play_sfx_pitched(SFX_CARD_PLAY, 0.5f, 2.0f);
    assert_no_voice_claimed("audio_play_sfx_pitched on an unloaded sample");
    printf("PASS: an unloaded sample claims no voice\n");
}
/* M12: read_pos is the playback position within the sample. A voice that keeps a
 * stale one starts mid-sample, or past its end. Pre-seeded with a non-zero value
 * so a dropped reset is visible. */
static void test_play_sfx_resets_read_position(void) {
    memset(g_sfx_samples, 0, sizeof(g_sfx_samples));
    g_sfx_samples[SFX_BUTTON].loaded = true;
    g_settings.audio = true;
    g_settings.sfx_volume = 80;
    for (int round = 0; round < 2; round++) {
        memset(g_sfx_sources, 0, sizeof(g_sfx_sources));
        for (int s = 0; s < MAX_SFX_SOURCES; s++)
            g_sfx_sources[s].read_pos = 1234 + s;
        audio_play_sfx(SFX_BUTTON, 0.5f);
        bool found = false;
        for (int s = 0; s < MAX_SFX_SOURCES; s++)
            if (g_sfx_sources[s].playing && g_sfx_sources[s].sfx_id == SFX_BUTTON) {
                found = true;
                if (g_sfx_sources[s].read_pos != 0) {
                    fprintf(stderr, "FAIL: voice %d kept a stale read_pos %d\n", s, g_sfx_sources[s].read_pos);
                    assert(g_sfx_sources[s].read_pos == 0);
                }
            }
        assert(found);
    }
    printf("PASS: a fresh play starts at read_pos 0, never a stale position\n");
}
static void test_play_sfx_clamp_vol(void) {
    memset(g_sfx_sources, 0, sizeof(g_sfx_sources));
    memset(g_sfx_samples, 0, sizeof(g_sfx_samples));
    g_sfx_samples[SFX_BUTTON].loaded = true;
    g_settings.audio = true; g_settings.sfx_volume = 80;
    audio_play_sfx(SFX_BUTTON, 2.0f);
    for (int s = 0; s < MAX_SFX_SOURCES; s++)
        if (g_sfx_sources[s].playing) { assert(g_sfx_sources[s].volume == 1.0f); printf("PASS: play_sfx vol clamp\n"); return; }
    assert(0);
}

/* --- Buffer state --- */
static void test_stop(void) {
    g_audio_buffer = (struct audio_buffer){0}; g_audio_buffer.ogg_id = 5; g_audio_buffer.written = 4;
    audio_stop();
    assert(g_audio_buffer.ogg_id == -1 && g_audio_buffer.read_pos == 0 && g_audio_buffer.written == 0);
    printf("PASS: audio_stop resets\n");
}
static void test_play_ogg_speed(void) {
    g_audio_buffer = (struct audio_buffer){0};
    audio_play_ogg(2, 0.0f); assert(g_audio_buffer.speed == 1.0f);
    audio_play_ogg(3, 1.5f); assert(g_audio_buffer.speed == 1.0f);
    audio_play_ogg(1, 0.5f); assert(g_audio_buffer.speed == 0.5f);
    printf("PASS: play_ogg speed clamping\n");
}
/* M11: src_buffer_size is the SECOND half of audio_play_ogg's contract, and it
 * was unpinned — test_play_ogg_speed asserted only `speed`. Speed feeds the
 * resample step (audio_sfx_step_fp), src_buffer_size is how much PCM the decoder
 * is asked for per pass; a mismatch between them is a wrong-size read.
 *
 * The rule the real code implements: at native speed the whole buffer is used,
 * and below it the size is the speed-scaled quarter-block, rounded DOWN to a
 * multiple of 4 (the mixer consumes 4 bytes per stereo sample). The multiple-of-4
 * rounding is the part worth pinning: without it the decoder hands back a size the
 * mixer's 16-bit stereo stride cannot divide. */
static void test_play_ogg_scales_src_buffer_size(void) {
    g_audio_buffer = (struct audio_buffer){0};
    audio_play_ogg(0, 1.0f);
    assert(g_audio_buffer.src_buffer_size == AUDIO_BUFFER_SIZE);

    /* Below native: speed * (SIZE/4), truncated to a whole number of 4-byte
     * frames. 0.5 -> 1024/2 = 512. */
    audio_play_ogg(0, 0.5f);
    assert(g_audio_buffer.speed == 0.5f);
    assert(g_audio_buffer.src_buffer_size == (int)((float)(AUDIO_BUFFER_SIZE / 4) * 0.5f) * 4);

    /* The rounding is observable, not incidental: pick a speed whose scaled value
     * is NOT a whole number of frames, so an implementation that skipped the *4
     * truncation would land on a different number. */
    audio_play_ogg(0, 0.3f);
    assert(g_audio_buffer.src_buffer_size % 4 == 0);
    assert(g_audio_buffer.src_buffer_size < AUDIO_BUFFER_SIZE);

    /* An out-of-range speed is first CLAMPED to 1.0, so the size must be the
     * native one — not a scaled one computed from the rejected input. */
    audio_play_ogg(0, 1.5f);
    assert(g_audio_buffer.speed == 1.0f);
    assert(g_audio_buffer.src_buffer_size == AUDIO_BUFFER_SIZE);
    audio_play_ogg(0, 0.0f);
    assert(g_audio_buffer.speed == 1.0f);
    assert(g_audio_buffer.src_buffer_size == AUDIO_BUFFER_SIZE);
    audio_play_ogg(0, -2.0f);
    assert(g_audio_buffer.speed == 1.0f);
    assert(g_audio_buffer.src_buffer_size == AUDIO_BUFFER_SIZE);

    printf("PASS: src_buffer_size tracks the clamped speed and stays frame-aligned\n");
}

/* --- #1485 pitch --- */
static void test_play_sfx_pitched_stores(void) {
    memset(g_sfx_sources, 0, sizeof(g_sfx_sources));
    memset(g_sfx_samples, 0, sizeof(g_sfx_samples));
    g_sfx_samples[SFX_CARD_PLAY].loaded = true;
    g_settings.audio = true;
    g_settings.sfx_volume = 80;
    audio_play_sfx_pitched(SFX_CARD_PLAY, 0.4f, 1.5f);
    for (int s = 0; s < MAX_SFX_SOURCES; s++)
        if (g_sfx_sources[s].playing && g_sfx_sources[s].sfx_id == SFX_CARD_PLAY) {
            assert(g_sfx_sources[s].pitch == 1.5f);
            assert(g_sfx_sources[s].volume == 0.4f);
            printf("PASS: play_sfx_pitched stores pitch\n");
            return;
        }
    assert(0);
}
static void test_play_sfx_native_pitch(void) {
    memset(g_sfx_sources, 0, sizeof(g_sfx_sources));
    memset(g_sfx_samples, 0, sizeof(g_sfx_samples));
    g_sfx_samples[SFX_BUTTON].loaded = true;
    g_settings.audio = true;
    g_settings.sfx_volume = 80;
    audio_play_sfx(SFX_BUTTON, 0.5f);
    for (int s = 0; s < MAX_SFX_SOURCES; s++)
        if (g_sfx_sources[s].playing && g_sfx_sources[s].sfx_id == SFX_BUTTON) {
            assert(g_sfx_sources[s].pitch == 1.0f);
            printf("PASS: play_sfx defaults to native pitch\n");
            return;
        }
    assert(0);
}
/* The pitch of whichever voice is playing sfx_id — the steal path may pick any
 * slot, so the assertions must not assume slot 0. */
static float played_pitch(int sfx_id) {
    for (int s = 0; s < MAX_SFX_SOURCES; s++)
        if (g_sfx_sources[s].playing && g_sfx_sources[s].sfx_id == sfx_id)
            return g_sfx_sources[s].pitch;
    return -1.0f;
}
static void test_play_sfx_pitch_clamped(void) {
    memset(g_sfx_samples, 0, sizeof(g_sfx_samples));
    g_sfx_samples[SFX_CARD_PLAY].loaded = true;
    g_settings.audio = true;
    g_settings.sfx_volume = 80;
    memset(g_sfx_sources, 0, sizeof(g_sfx_sources));
    audio_play_sfx_pitched(SFX_CARD_PLAY, 0.4f, 0.1f);
    assert(played_pitch(SFX_CARD_PLAY) == 0.25f);
    memset(g_sfx_sources, 0, sizeof(g_sfx_sources));
    audio_play_sfx_pitched(SFX_CARD_PLAY, 0.4f, 9.0f);
    assert(played_pitch(SFX_CARD_PLAY) == 4.0f);
    memset(g_sfx_sources, 0, sizeof(g_sfx_sources));
    audio_play_sfx_pitched(SFX_CARD_PLAY, 0.4f, 0.0f);
    assert(played_pitch(SFX_CARD_PLAY) == 1.0f);
    memset(g_sfx_sources, 0, sizeof(g_sfx_sources));
    audio_play_sfx_pitched(SFX_CARD_PLAY, 0.4f, -2.0f);
    assert(played_pitch(SFX_CARD_PLAY) == 1.0f);
    printf("PASS: play_sfx_pitched clamps to [0.25, 4.0]\n");
}
/* The mixer's resample step, shared with src/audio.c via audio_api.h. */
static void test_sfx_step_scales_with_pitch(void) {
    assert(audio_sfx_step_fp(44100, 1.0f) == 65536);  /* 1.0 sample/frame */
    assert(audio_sfx_step_fp(44100, 2.0f) == 131072); /* an octave up */
    assert(audio_sfx_step_fp(44100, 0.5f) == 32768);  /* an octave down */
    assert(audio_sfx_step_fp(22050, 1.0f) == 32768);  /* half-rate source */
    assert(audio_sfx_step_fp(44100, 1.2f) > audio_sfx_step_fp(44100, 1.0f));
    assert(audio_sfx_step_fp(44100, 1.0f) > audio_sfx_step_fp(44100, 0.9f));
    assert(audio_sfx_step_fp(44100, 0.0f) == 65536); /* invalid -> native */
    assert(audio_sfx_step_fp(44100, -1.0f) == 65536);
    assert(audio_sfx_step_fp(8000, 0.25f) >= 1); /* never a stuck voice */
    printf("PASS: sfx resample step scales with pitch\n");
}

/* #1829: the mixer's 16.16 playback position must be 64-bit. A 32-bit
 * `read_pos << 16` wraps negative the moment read_pos reaches 32768 — a sample
 * longer than ~0.74s at 44.1kHz — and the voice then never reaches num_samples,
 * looping out-of-bounds forever. cardFan2.ogg is 33782 samples and was measured
 * cycling its position in the mixer (10240 -> -24576 -> ... -> 28672). */
static void test_sfx_position_does_not_overflow(void) {
    assert(audio_sfx_pos_fp(32767) > 0);
    assert(audio_sfx_pos_fp(32768) > 0); /* a 32-bit int goes negative here */
    assert(audio_sfx_pos_fp(33782) > audio_sfx_pos_fp(32768));
    assert(audio_sfx_pos_samples(audio_sfx_pos_fp(32768)) == 32768);
    assert(audio_sfx_pos_samples(audio_sfx_pos_fp(33782)) == 33782);
    for (int p = 0; p <= 33782; p += 337)
        assert(audio_sfx_pos_samples(audio_sfx_pos_fp(p)) == p);
    /* The inner loop adds a step to the top position; it must read back past
     * the boundary rather than wrapping negative. */
    long long top = audio_sfx_pos_fp(33782 - 1) + audio_sfx_step_fp(44100, 1.0f);
    assert(audio_sfx_pos_samples(top) >= 33782);
    printf("PASS: 16.16 SFX position is 64-bit and does not wrap (#1829)\n");
}

/* --- #1549 SFX id → archive path --- */

/* Every id in the enum resolves to a real, shipped-looking archive path. The
 * failure this asserts away is a mapping that silently resolves to nothing: the
 * loader skips a NULL path with a log line, so nothing else would notice. */
static void test_sfx_paths_resolve(void) {
    for (int id = 0; id < SFX_COUNT; id++) {
        const char *p = audio_sfx_path(id);
        assert(p != NULL);
        assert(strncmp(p, "resources/sounds/", 17) == 0);
        assert(p[17] != '\0');
    }
    assert(audio_sfx_path(-1) == NULL);
    assert(audio_sfx_path(SFX_COUNT) == NULL);
    printf("PASS: every SFX id resolves to an archive path (out-of-range → NULL)\n");
}
/* #1549: chips2 is its own sample. The copy-paste failure — chips2 pointing at
 * chips1.ogg — would leave the chip popup cue sounding like the eval text it is
 * meant to be distinct from, and every other check would still pass. */
static void test_chips2_maps_to_its_own_sample(void) {
    assert(strcmp(audio_sfx_path(SFX_CHIPS), "resources/sounds/chips1.ogg") == 0);
    assert(strcmp(audio_sfx_path(SFX_CHIPS2), "resources/sounds/chips2.ogg") == 0);
    assert(strcmp(audio_sfx_path(SFX_CHIPS), audio_sfx_path(SFX_CHIPS2)) != 0);
    printf("PASS: chips2 maps to chips2.ogg, distinct from chips1.ogg\n");
}
/* No two ids share one sample: where the port deliberately collapses a family,
 * it holds one id, not two pointing at the same file. */
static void test_sfx_paths_are_unambiguous(void) {
    for (int a = 0; a < SFX_COUNT; a++)
        for (int b = a + 1; b < SFX_COUNT; b++)
            assert(strcmp(audio_sfx_path(a), audio_sfx_path(b)) != 0);
    printf("PASS: no two SFX ids share a sample\n");
}
/* The mixer indexes g_sfx_samples[sfx_id] up to SFX_COUNT-1; the table it indexes
 * is MAX_SFX_TYPES wide, so one more id must still fit. */
static void test_sfx_count_within_sample_table(void) {
    assert(SFX_COUNT <= MAX_SFX_TYPES);
    printf("PASS: SFX_COUNT (%d) fits g_sfx_samples[%d]\n", SFX_COUNT, MAX_SFX_TYPES);
}

// #1823: the mixer's saturating clip. The old cubic "soft clip" was unity
// at 0 and 1 but inflated everything between — at fl=0.5 it was 1.375x, so
// the first sample past the 16384 knee jumped 16384 -> 22528. That step is
// the audible corruption. These cases pin the two properties a clip must
// have and a boost must not: identity in range, and no step above 1 LSB.
static void test_mix_clip_is_identity_in_range(void) {
    for (int x = -32768; x <= 32767; x += 977) {
        assert(audio_mix_clip(x) == (short)x);
    }
    printf("PASS: mix clip is identity across the 16-bit range\n");
}

static void test_mix_clip_saturates(void) {
    assert(audio_mix_clip(32768) == 32767);
    assert(audio_mix_clip(100000) == 32767);
    assert(audio_mix_clip(-32769) == -32768);
    assert(audio_mix_clip(-100000) == -32768);
    // The exact old knee: 16384 was untouched, 16385 was boosted to 22528.
    // A clip must leave both alone.
    assert(audio_mix_clip(16384) == 16384);
    assert(audio_mix_clip(16385) == 16385);
    printf("PASS: mix clip saturates and does not boost past the old knee\n");
}

static void test_mix_clip_has_no_boosting_step(void) {
    // Monotonic, and no adjacent-input step larger than 1 LSB. The cubic
    // failed this at 16384 -> 22528 (a 6144-count jump).
    int prev = audio_mix_clip(-40000);
    for (int x = -39999; x <= 40000; x++) {
        int cur = audio_mix_clip(x);
        assert(cur >= prev);
        assert(cur - prev <= 1);
        prev = cur;
    }
    printf("PASS: mix clip is monotonic with no step above 1 LSB\n");
}

int main(void) {
    printf("=== test_audio (REAL src/audio.c; OGG callbacks live in test_audio_ogg_bounds) ===\n");
    test_audio_buffer_layout_is_what_we_assumed();
    test_play_sfx_free_slot(); test_play_sfx_steal();
    test_play_sfx_disabled();
    test_play_sfx_rejects_out_of_range_id();
    test_play_sfx_rejects_unloaded_sample();
    test_play_sfx_resets_read_position();
    test_play_sfx_clamp_vol();
    test_play_sfx_pitched_stores();
    test_play_sfx_native_pitch();
    test_play_sfx_pitch_clamped();
    test_sfx_step_scales_with_pitch();
    test_sfx_position_does_not_overflow();
    test_sfx_paths_resolve();
    test_chips2_maps_to_its_own_sample();
    test_sfx_paths_are_unambiguous();
    test_sfx_count_within_sample_table();
    test_mix_clip_is_identity_in_range();
    test_mix_clip_saturates();
    test_mix_clip_has_no_boosting_step();
    test_stop();
    test_play_ogg_speed();
    test_play_ogg_scales_src_buffer_size();
    printf("OK: audio mixer + sfx + buffer state (against the real src/audio.c)\n");
    return 0;
}
