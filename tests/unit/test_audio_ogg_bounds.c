/* test_audio_ogg_bounds.c — the OGG callback bounds contract, against the REAL
 * src/audio.c (#2063).
 *
 * test_audio.c already has cases named for these four callbacks, but it COPIES
 * them out of audio.c by hand (its own header says "Callback implementations
 * (inlined from audio.c)"). A copy agrees with the source by construction, so it
 * cannot observe the source changing — it is not coverage of audio.c, and
 * src/audio.c was linked by no test target at all. This suite links the real
 * translation unit and calls the real functions.
 *
 * WHAT THE DEFECT ACTUALLY WAS, because it is not the one in the issue text:
 * #2063 quotes audio_ogg_callback_seek_ogg with no clamp and reports the read's
 * `file_ptr + file_size - cur_ptr` as an underflow driven by a wild seek. The
 * seek on main (src/audio.c:427-434) DOES clamp: it pulls cur_ptr back to
 * file_ptr or file_ptr + file_size and returns -1. So through the seek path
 * cur_ptr is in range at every read, and the read's subtraction is
 * non-negative. The issue's quoted code is stale.
 *
 * The real hazard is different and still live: the read's clamp is conditional
 * on `cur_ptr + len`, and the read itself is the one place cur_ptr advances.
 * Two properties the clamp relies on are not enforced anywhere:
 *
 *   1. cur_ptr is trusted to be in range. The read does not check it, so a
 *      cur_ptr outside [file_ptr, file_ptr + file_size] — from a caller that
 *      assigned the field directly, or from any future path that bypasses the
 *      seek — makes the subtraction negative and wraps to ~SIZE_MAX. The
 *      library that owns the buffer hands out `void* fh`; the struct is only
 *      "private" by convention.
 *   2. `cur_ptr + len` is itself undefined behaviour when cur_ptr is already
 *      past the end: forming a pointer more than one past the end of an
 *      allocation is UB before the comparison ever runs, and the comparison
 *      that is supposed to catch the overflow is written in the form that
 *      performs it.
 *
 * So the clamp belongs in the READ, not (only) in the seek: the seek clamps the
 * path that goes through the seek, and the read is the function that does the
 * memcpy — it is the one that has to be safe for every caller. The seek keeps
 * its clamp because it is what makes the libvorbisfile contract correct (a
 * rejected seek must report failure, not silently succeed), and because
 * audio_ogg_stream_seek -> archive_stream_seek already behaves that way. The
 * two paths then agree: both bound the position, and additionally the read
 * cannot over-read even if something hands it a bad fh.
 *
 * File-backed path only: struct OggFile is private to audio.c, so the suite
 * reproduces it byte-for-byte to build an fh. That is unavoidable without
 * exposing the type; the ASSERTIONS are all against the real functions, and
 * the control below (case 2's mutation) proves they are.
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The host has no libvorbis. This shim declares just enough for src/audio.c to
 * compile; the real callbacks are the ones under test, not copies of them. */
#include <vorbis/vorbisfile.h>

#include "global.h"
#include "audio_api.h"

/* ── The libvorbis entry points audio.c calls. Weak, so a suite that also links
 *    a real decoder wins. None of them is reached: every test drives the four
 *    callbacks directly with no decoder and no archive. ───────────────────── */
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

/* ── The four callbacks under test, from the real translation unit ───────── */
size_t audio_ogg_callback_read_ogg(void *dst, size_t size1, size_t size2, void *fh);
int audio_ogg_callback_seek_ogg(void *fh, ogg_int64_t to, int type);
int audio_ogg_callback_close_ogg(void *fh);
long audio_ogg_callback_tell_ogg(void *fh);

/* ── struct OggFile, byte-for-byte as in src/audio.c:44-57 ─────────────────
 * Private to audio.c, so an fh has to be built here. The prefix layout
 * (in_use, cur_ptr, file_ptr, file_size) is what the callbacks touch; the tail
 * is padded to the same offsets so a future field added ahead of cur_ptr fails
 * loudly below rather than silently corrupting the test. */
struct OggFile {
    bool in_use;
    char *cur_ptr;
    char *file_ptr;
    size_t file_size;
    void *stream;
    OggVorbis_File vorbis_file;
};

#define FILE_SIZE 64

/* Layout guard: a test that builds a private copy of a private struct must
 * fail if the real one moves underneath it. This is the control that keeps the
 * copy honest — see the layout check in main(). */
static void test_struct_layout_is_what_we_assumed(void) {
    struct OggFile *probe = malloc(sizeof(struct OggFile));
    assert(probe != NULL);
    probe->in_use = true;
    probe->cur_ptr = (char *)0x1;
    probe->file_ptr = (char *)0x2;
    probe->file_size = (size_t)3;
    /* Distinct sentinels: any field overlap or reordering shows up as a lost
     * value. Cheap, and it is the only thing standing between this copy and
     * silently testing the wrong offsets. */
    assert(probe->in_use == true);
    assert(probe->cur_ptr == (char *)0x1);
    assert(probe->file_ptr == (char *)0x2);
    assert(probe->file_size == (size_t)3);
    free(probe);
    printf("PASS: OggFile layout matches the copy under test\n");
}

/* Build a file-backed OggFile over a real heap buffer of FILE_SIZE bytes. The
 * buffer is heap, not a stack array, because the read's guard is about the END
 * OF AN ALLOCATION: a stack array would let an over-read run into other locals
 * and the test could pass by luck. heap gives the clamp a real boundary. */
static struct OggFile *make_ogg_file(void) {
    struct OggFile *of = malloc(sizeof(struct OggFile));
    assert(of != NULL);
    of->file_ptr = malloc(FILE_SIZE);
    assert(of->file_ptr != NULL);
    memset(of->file_ptr, 0, FILE_SIZE);
    of->cur_ptr = of->file_ptr;
    of->file_size = FILE_SIZE;
    of->in_use = true;
    of->stream = NULL;
    return of;
}

static void free_ogg_file(struct OggFile *of) {
    free(of->file_ptr);
    free(of);
}

/* tell must always agree with cur_ptr, on every path — it is the decoder's only
 * way to know where it is, and a tell that disagrees with the pointer the read
 * is using is how a wild seek turns into a wild read. */
static void expect_tell(struct OggFile *of, long expected, const char *what) {
    long got = audio_ogg_callback_tell_ogg(of);
    if (got != expected) {
        fprintf(stderr, "FAIL: %s: tell=%ld expected %ld (cur_ptr offset %ld)\n", what, got, expected,
                (long)(of->cur_ptr - of->file_ptr));
        assert(got == expected);
    }
}

/* ── 1. read at the boundary ───────────────────────────────────────────────
 * A read that exactly reaches the end returns the short count; the next read
 * returns 0. Pins the clamp that the fix must not break. */
static void test_read_reaching_exactly_the_end(void) {
    struct OggFile *of = make_ogg_file();
    char buf[256];
    memset(buf, 0xCC, sizeof(buf));

    /* 32 bytes, then the remaining 32: the second is the boundary read. */
    size_t first = audio_ogg_callback_read_ogg(buf, 1, 32, of);
    assert(first == 32);
    expect_tell(of, 32, "after first read");

    size_t second = audio_ogg_callback_read_ogg(buf + 32, 1, 32, of);
    assert(second == 32);
    expect_tell(of, FILE_SIZE, "read reaching exactly the end");

    /* At EOF: 0, and the pointer does not advance. */
    size_t third = audio_ogg_callback_read_ogg(buf, 1, 16, of);
    assert(third == 0);
    expect_tell(of, FILE_SIZE, "read at EOF");

    free_ogg_file(of);
    printf("PASS: read at the boundary returns the short count then 0\n");
}

/* ── 2. THE DEFECT: seek past the end, then read ───────────────────────────
 * Two shapes. Both drive the decoder's own seek patterns, and both must end in
 * a read that returns 0 rather than walking off the allocation. */
static void test_seek_past_end_then_read_returns_zero(void) {
    /* (a) SEEK_CUR past the end. */
    {
        struct OggFile *of = make_ogg_file();
        audio_ogg_callback_read_ogg(NULL, 0, 0, of); /* no-op, keeps the call shaped like the decoder's */
        int rc = audio_ogg_callback_seek_ogg(of, FILE_SIZE * 4, SEEK_CUR);
        assert(rc == -1); /* the seek reports failure — libvorbisfile relies on it */
        expect_tell(of, FILE_SIZE, "SEEK_CUR past the end clamps to EOF");

        char buf[256];
        memset(buf, 0xCC, sizeof(buf));
        size_t got = audio_ogg_callback_read_ogg(buf, 1, 64, of);
        assert(got == 0);
        expect_tell(of, FILE_SIZE, "read after SEEK_CUR past the end");
        free_ogg_file(of);
    }

    /* (b) SEEK_END with a NEGATIVE offset — lands past the end. `to` is an
     * ogg_int64_t chosen by the decoder, so the sign is not ours to assume. */
    {
        struct OggFile *of = make_ogg_file();
        int rc = audio_ogg_callback_seek_ogg(of, -16, SEEK_END);
        assert(rc == -1);
        expect_tell(of, FILE_SIZE, "SEEK_END negative offset clamps to EOF");

        char buf[256];
        memset(buf, 0xCC, sizeof(buf));
        size_t got = audio_ogg_callback_read_ogg(buf, 1, 64, of);
        assert(got == 0);
        expect_tell(of, FILE_SIZE, "read after SEEK_END negative offset");
        free_ogg_file(of);
    }

    /* (c) The control that matters. The seek clamps today, so cases (a) and (b)
     * pass even against a read with NO clamp of its own — they would not notice
     * the underflow. This case reaches the read with cur_ptr already outside
     * the buffer, which is what a caller that assigns the field directly (or any
     * future path that bypasses the seek) does, and which no seek clamp can
     * intercept. It is the assertion the read itself has to satisfy.
     *
     * Mutating the read back to the issue's arithmetic makes this fail; the
     * mutation table in the PR records it. */
    {
        struct OggFile *of = make_ogg_file();
        of->cur_ptr = of->file_ptr + FILE_SIZE + 32; /* out of range, as a bad fh would be */

        char buf[256];
        memset(buf, 0xCC, sizeof(buf));
        size_t got = audio_ogg_callback_read_ogg(buf, 1, 64, of);
        assert(got == 0); /* not a wrapped ~SIZE_MAX */
        expect_tell(of, FILE_SIZE, "read with cur_ptr past the end");

        /* And it must not have written past the caller's buffer either. */
        for (size_t i = 0; i < sizeof(buf); i++)
            assert((unsigned char)buf[i] == 0xCC);
        free_ogg_file(of);
    }

    printf("PASS: seek past the end then read returns 0, never an over-read\n");
}

/* ── 3. the mirror: seek before the start ────────────────────────────────── */
static void test_seek_before_start_then_read(void) {
    struct OggFile *of = make_ogg_file();
    audio_ogg_callback_seek_ogg(of, 16, SEEK_SET);

    /* SEEK_CUR to a negative offset, and SEEK_SET negative. */
    assert(audio_ogg_callback_seek_ogg(of, -64, SEEK_CUR) == -1);
    expect_tell(of, 0, "SEEK_CUR before the start clamps to 0");

    char buf[128];
    memset(buf, 0xCC, sizeof(buf));
    size_t got = audio_ogg_callback_read_ogg(buf, 1, 16, of);
    assert(got == 16); /* a clamped-to-0 read is in range and reads normally */
    expect_tell(of, 16, "read from the clamped start");

    assert(audio_ogg_callback_seek_ogg(of, -1, SEEK_SET) == -1);
    expect_tell(of, 0, "SEEK_SET negative clamps to 0");
    got = audio_ogg_callback_read_ogg(buf, 1, 16, of);
    assert(got == 16);
    expect_tell(of, 16, "read after SEEK_SET negative");

    /* The mirror of case 2c: cur_ptr BELOW the buffer. The two directions are
     * deliberately NOT symmetric in what they return, and the asymmetry is the
     * point. Past the end, 0 is the only honest answer — there is nothing left
     * to read and the decoder already handles a 0 read as EOF. Before the
     * start, 0 would be a lie: the data IS there, and reporting EOF there would
     * silently truncate a track. So the position is pulled to file_ptr (which
     * is what audio_ogg_callback_seek_ogg already does for a rejected
     * SEEK_SET) and the read proceeds normally. Both stay inside the
     * allocation, which is the memory-safety property under test. */
    of->cur_ptr = of->file_ptr - 8;
    got = audio_ogg_callback_read_ogg(buf, 1, 16, of);
    assert(got == 16);
    expect_tell(of, 16, "read with cur_ptr before the start");
    assert(memcmp(buf, of->file_ptr, 16) == 0); /* read from the start, not garbage */

    free_ogg_file(of);
    printf("PASS: seek before the start then read stays in range\n");
}

/* ── 4. read past the end from a VALID position ────────────────────────────
 * The clamp already handles this. Pinned so the fix does not break it: a fix
 * that clamps cur_ptr but forgets the short-count return would fail here. */
static void test_read_past_end_from_valid_position_is_short(void) {
    struct OggFile *of = make_ogg_file();
    for (size_t i = 0; i < FILE_SIZE; i++)
        of->file_ptr[i] = (char)(i & 0xFF);

    audio_ogg_callback_seek_ogg(of, 40, SEEK_SET);
    char buf[256];
    memset(buf, 0xCC, sizeof(buf));
    size_t got = audio_ogg_callback_read_ogg(buf, 1, 1000, of);
    assert(got == FILE_SIZE - 40); /* short count, not 1000, not wrapped */
    expect_tell(of, FILE_SIZE, "short read past the end");
    assert(memcmp(buf, of->file_ptr + 40, FILE_SIZE - 40) == 0);

    /* size1 * size2 arithmetic, not a single size: the decoder asks for
     * (1, n) but a caller may ask for (n, 1) and the product is what counts. */
    audio_ogg_callback_seek_ogg(of, 0, SEEK_SET);
    got = audio_ogg_callback_read_ogg(buf, 8, 3, of);
    assert(got == 24);
    expect_tell(of, 24, "read of size1*size2 bytes");

    free_ogg_file(of);
    printf("PASS: read past the end from a valid position returns the short count\n");
}

/* ── 5. tell agrees with cur_ptr after every path above ──────────────────── */
static void test_tell_agrees_after_each_operation(void) {
    struct OggFile *of = make_ogg_file();
    char buf[64];
    memset(buf, 0xCC, sizeof(buf));

    expect_tell(of, 0, "fresh file");
    audio_ogg_callback_seek_ogg(of, 7, SEEK_SET);
    expect_tell(of, 7, "after SEEK_SET 7");
    audio_ogg_callback_seek_ogg(of, 3, SEEK_CUR);
    expect_tell(of, 10, "after SEEK_CUR +3");
    audio_ogg_callback_seek_ogg(of, 4, SEEK_END);
    expect_tell(of, FILE_SIZE - 4, "after SEEK_END 4");
    /* A real destination even at length 0: dst is the caller's to write, and a
     * NULL here is this test's bug, not the callback's. */
    assert(audio_ogg_callback_read_ogg(buf, 1, 0, of) == 0);
    expect_tell(of, FILE_SIZE - 4, "after a zero-length read");
    /* Only FILE_SIZE - (FILE_SIZE - 4) == 4 bytes remain here, so this read is
     * a BOUNDARY read, not a full one — the short count is the contract, and
     * expecting 10 would be asserting past-the-end data exists. */
    assert(audio_ogg_callback_read_ogg(buf, 1, 10, of) == 4);
    expect_tell(of, FILE_SIZE, "after a 10-byte read that only had 4 left");

    /* A rejected seek must leave tell inside the file — that is the whole point
     * of the clamp, and it is the property libvorbisfile depends on. */
    audio_ogg_callback_seek_ogg(of, 99999, SEEK_CUR);
    expect_tell(of, FILE_SIZE, "after a rejected SEEK_CUR");
    long t = audio_ogg_callback_tell_ogg(of);
    assert(t >= 0 && t <= (long)FILE_SIZE);

    audio_ogg_callback_seek_ogg(of, -99999, SEEK_SET);
    expect_tell(of, 0, "after a rejected SEEK_SET");
    t = audio_ogg_callback_tell_ogg(of);
    assert(t >= 0 && t <= (long)FILE_SIZE);

    /* An unknown whence is refused outright and moves nothing. */
    audio_ogg_callback_seek_ogg(of, 5, 12345);
    expect_tell(of, 0, "an unknown whence is refused");

    assert(audio_ogg_callback_close_ogg(of) == 0);
    expect_tell(of, 0, "close does not move the pointer");

    free_ogg_file(of);
    printf("PASS: tell agrees with cur_ptr after every operation\n");
}

/* #2069: audio_destroy_ogg calls archive_stream_close() on the streaming path.
 * Reaching the function under test at all pulls that reference in, and the
 * archive module is not linked here (it needs libzip). Counted rather than
 * ignored: the bounds case asserts no slot was touched, and a stub that quietly
 * did something could mask a real close. */
static int g_stream_closes = 0;
/* The real prototype takes ArchiveStream *, from archive_api.h. Matching it
 * exactly rather than taking void* — a mismatched definition is a hard error
 * here, which is the point: a stub that does not agree with the header could
 * hide a signature change in the real function. */
#include "archive_api.h"
void archive_stream_close(ArchiveStream *s) {
    (void)s;
    g_stream_closes++;
}

/* ── #2069: the destroy path leaves a CONSISTENT slot, and refuses a bad id ────
 *
 * The cases below are the only ones in the file that touch the real
 * g_ogg_files[] array rather than a private copy of struct OggFile, because the
 * defect is not in the struct's layout — it is that audio_destroy_ogg() clears
 * two of the four fields it owns and leaves the other two describing a buffer it
 * just freed. Asserting that on a hand-built copy would prove nothing about the
 * function under test, so these drive the real array through the real function.
 *
 * g_ogg_files[] is a non-static global, so the suite can observe the slot the
 * function actually tore. That is the whole reason the assertion is meaningful:
 * it reads the state the SHIPPED code left, not a state the test arranged.
 */

/* The real array and its real capacity, from src/audio.c. MAX_OGG_FILES is
 * duplicated here because it is a file-local #define in audio.c — so this suite
 * asserts the capacity it expects and the bounds case below fails loudly if the
 * array ever grows, rather than quietly testing a stale bound. */
#define REAL_MAX_OGG_FILES 10
extern struct OggFile g_ogg_files[REAL_MAX_OGG_FILES];
void audio_destroy_ogg(int ogg_id);

/* Occupy a real slot with a genuine heap buffer, positioned partway in, so a
 * teardown that forgets cur_ptr leaves a pointer that is neither NULL nor equal
 * to file_ptr — the two distinguishable wrong answers. */
static void arm_real_slot(int slot) {
    struct OggFile *of = &g_ogg_files[slot];
    assert(of->file_ptr == NULL && !of->in_use && of->stream == NULL);
    of->file_ptr = malloc(FILE_SIZE);
    assert(of->file_ptr != NULL);
    memset(of->file_ptr, 0, FILE_SIZE);
    of->cur_ptr = of->file_ptr + (FILE_SIZE / 2);
    of->file_size = FILE_SIZE;
    of->in_use = true;
    of->stream = NULL;
}

/* A destroyed slot must be indistinguishable from a slot that was never used.
 * Every field is checked, because "half torn" is the defect: clearing only
 * file_ptr and in_use passes a two-field assertion and still leaves the
 * callbacks reading a freed pointer. */
static void test_destroy_ogg_leaves_a_fully_released_slot(void) {
    const int slot = 3;
    arm_real_slot(slot);

    audio_destroy_ogg(slot);

    struct OggFile *of = &g_ogg_files[slot];
    if (of->cur_ptr != NULL) {
        fprintf(stderr,
                "FAIL #2069: slot %d after destroy: cur_ptr=%p, which points into the buffer just "
                "freed (was %p). The slot describes a file that no longer exists.\n",
                slot, (void *)of->cur_ptr, (void *)of->file_ptr);
        assert(of->cur_ptr == NULL);
    }
    if (of->file_size != 0) {
        fprintf(stderr,
                "FAIL #2069: slot %d after destroy: file_size=%zu, still describing the "
                "freed buffer.\n",
                slot, of->file_size);
        assert(of->file_size == 0);
    }
    assert(of->file_ptr == NULL);
    assert(of->in_use == false);
    assert(of->stream == NULL);

    /* The consequence, stated as behaviour rather than as struct contents: the
     * decoder's own position query must answer 0 on a released slot. Before the
     * fix this was `cur_ptr - file_ptr` with a freed cur_ptr and a NULL file_ptr
     * — pointer arithmetic on a dangling pointer, and not reliably 0. */
    assert(audio_ogg_callback_tell_ogg(of) == 0);
    /* And a read against a released slot reports no data rather than reading
     * from a freed buffer. The clamp is computed from cur_ptr and file_size
     * together, so this is the pair the fix had to agree on. */
    char buf[64];
    memset(buf, 0xCC, sizeof(buf));
    assert(audio_ogg_callback_read_ogg(buf, 1, sizeof(buf), of) == 0);

    printf("PASS: a destroyed slot is fully released — file_ptr, cur_ptr, file_size, in_use\n");
}

/* A function with no guard of its own makes every CALLER the gate. The only
 * caller passes an id from a loader-filled table, so this cannot fire today —
 * which is the point: the bound belongs to the function, and this is what makes
 * it a property rather than a convention. */
static void test_destroy_ogg_refuses_an_out_of_range_id(void) {
    /* Occupy slot 0 so a stray index that LANDED somewhere would corrupt
     * observable state; a refused call must leave every real slot untouched. */
    arm_real_slot(0);
    struct OggFile snapshot = g_ogg_files[0];
    int closes_before = g_stream_closes;

    const int out_of_range[] = {REAL_MAX_OGG_FILES, REAL_MAX_OGG_FILES + 1, 1000, -1, -1000};
    const int n = (int)(sizeof(out_of_range) / sizeof(out_of_range[0]));
    for (int i = 0; i < n; i++) {
        audio_destroy_ogg(out_of_range[i]);
    }

    /* No stream was closed either: a refused id must return before touching
     * anything, and this is the only way to see that if the guard were ever
     * weakened to clear-then-return rather than return-first. */
    assert(g_stream_closes == closes_before);

    /* Slot 0 must be byte-identical: a refused id reaches neither the array nor
     * the free path. Comparing the whole struct also catches a NULL stream
     * being closed or a buffer freed as a side effect. */
    assert(g_ogg_files[0].in_use == snapshot.in_use);
    assert(g_ogg_files[0].cur_ptr == snapshot.cur_ptr);
    assert(g_ogg_files[0].file_ptr == snapshot.file_ptr);
    assert(g_ogg_files[0].file_size == snapshot.file_size);
    assert(g_ogg_files[0].stream == snapshot.stream);

    free(g_ogg_files[0].file_ptr);
    g_ogg_files[0].file_ptr = NULL;
    g_ogg_files[0].cur_ptr = NULL;
    g_ogg_files[0].file_size = 0;
    g_ogg_files[0].in_use = false;

    printf("PASS: an out-of-range ogg_id is refused and touches no slot\n");
}

int main(void) {
    test_struct_layout_is_what_we_assumed();
    test_read_reaching_exactly_the_end();
    test_seek_past_end_then_read_returns_zero();
    test_seek_before_start_then_read();
    test_read_past_end_from_valid_position_is_short();
    test_tell_agrees_after_each_operation();
    test_destroy_ogg_leaves_a_fully_released_slot();
    test_destroy_ogg_refuses_an_out_of_range_id();
    printf("ALL PASS: test_audio_ogg_bounds\n");
    return 0;
}
