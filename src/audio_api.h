#pragma once

#include <stddef.h> // NULL — audio_sfx_path() reports an unmapped id with it

// ============================================================================
//  Audio API — music playback and sound effects
// ============================================================================

void audio_init();
void audio_end();
void audio_update();
// Register or stop the hardware channel callback. When disabled the callback
// never runs (libpspaudiolib zeroes the buffer itself) — saves the
// silence-mixing CPU cost when audio is off.
void audio_set_enabled(bool enabled);
int audio_load_ogg_from_archive(char *filename);
void audio_play_ogg(int ogg_id, float speed);
void audio_stop();
void audio_destroy_ogg(int ogg_id);

// ─── Music Context Switching ───────────────────────────────────────────────

enum MusicContext {
    MUSIC_NONE = 0,
    MUSIC_MENU,
    MUSIC_SHOP,
    MUSIC_BLIND,
    MUSIC_BOSS,
    MUSIC_GAME_OVER,
    MUSIC_CONTEXT_COUNT
};

// Load all available music tracks from the archive.  Only music1.ogg exists
// for now; other slots will load once the corresponding OGG files are added.
void audio_init_music_contexts(void);

// Switch to the given music context: stops current track and starts the one
// mapped to this context.  Falls back to MUSIC_MENU if the context has no
// loaded track.  No-op if ctx is already playing.
void audio_set_music_context(enum MusicContext ctx);

// Unload all music tracks loaded by audio_init_music_contexts().
void audio_destroy_music_contexts(void);

// Returns true if a track is loaded for the given context (i.e. an OGG was
// successfully loaded for this MusicContext at init time).
bool audio_music_track_loaded(enum MusicContext ctx);

// ─── SFX (Sound Effects) ───────────────────────────────────────────────────

#define MAX_SFX_TYPES       32
#define MAX_SFX_SOURCES     6   // max simultaneous SFX voices
#define SFX_SAMPLE_RATE     22050  // decode SFX at 22050Hz mono to save memory

enum SfxId {
    SFX_BUTTON,     // UI button press
    SFX_CANCEL,     // Cancel/back navigation
    SFX_CARD_PLAY,  // Playing a card
    SFX_CARD_SLIDE, // Card sliding motion
    SFX_CARD_FAN,   // Card fanning out
    SFX_CHIPS,      // Chips increment during scoring
    SFX_CHIPS2,     // Chip-gain popup cue (chips2.ogg)
    SFX_MULT_HIT,   // Mult hit during scoring
    SFX_COIN,       // Money earn/spend
    SFX_TAROT,      // Tarot/planet card use
    SFX_TAROT2,     // Tarot re-flip (tarot2.ogg)
    SFX_GLASS,      // Glass card break
    SFX_GLASS2,     // Glass card break variant 2 (glass2.ogg)
    SFX_GLASS3,     // Glass card break variant 3 (glass3.ogg)
    SFX_GLASS4,     // Glass card break variant 4 (glass4.ogg)
    SFX_GLASS5,     // Glass card break variant 5 (glass5.ogg)
    SFX_GLASS6,     // Glass card break variant 6 (glass6.ogg)
    SFX_GENERIC1,   // Generic crack/pop (generic1.ogg — shatter)
    SFX_GONG,       // Gong (round start/end)
    SFX_WHOOSH,     // Whoosh (fast card move)
    SFX_HIGHLIGHT,  // Highlight/select
    SFX_SLICE,      // Discard slice
    SFX_NEGATIVE,   // Negative/eternal joker
    SFX_HOLO,       // Holographic/polychrome joker
    SFX_FOIL,       // Foil edition apply (foil1.ogg)
    SFX_POLYCHROME, // Polychrome edition apply (polychrome1.ogg)
    SFX_GOLD_SEAL,  // Gold seal activate
    SFX_WIN,        // Win round
    SFX_EXPLOSION,  // Big score explosion
    SFX_PAPER,      // Paper/card flip
    SFX_CRUMPLE,    // Card crumple (destroy)
    SFX_COUNT
};

struct SfxSample
{
    short *samples;        // PCM16 mono samples
    int num_samples;       // total sample count
    int sample_rate;       // sample rate (Hz, used for resample ratio in mixer)
    bool loaded;
};

struct SfxSource
{
    int sfx_id;            // which SFX type (-1 = unused)
    int read_pos;          // current playback position (samples)
    float volume;          // 0.0 - 1.0
    float pitch;           // playback rate multiplier, 1.0 = native (#1485)
    bool playing;
};

extern struct SfxSample g_sfx_samples[MAX_SFX_TYPES];
extern struct SfxSource g_sfx_sources[MAX_SFX_SOURCES];

// SFX/music mix saturating clip (#1823). The mixer used to apply a cubic
// "soft clip" — fl * (1.5 - 0.5*fl*fl) — which is unity at 0 and 1 but
// *inflates* everything between: at fl=0.5 it is 1.375x, so the first
// sample past the 16384 knee jumped 16384 -> 22528, an 6144-count (18.8%
// of full scale) discontinuity between adjacent samples. That is the
// audible corruption, and because it ran per voice it compounded as voices
// overlapped. A real clip is monotonic with no step above 1 LSB.
// Lives in the header, like audio_sfx_step_fp, so the mixer and the host
// tests share one definition and cannot drift.
static inline short audio_mix_clip(int mixed) {
    if (mixed > 32767) return 32767;
    if (mixed < -32768) return -32768;
    return (short)mixed;
}

// SFX resample step in 16.16 fixed-point, scaled by the voice's pitch (#1485).
// At 44.1 kHz a pitch of 1.0 is exactly 65536 (one sample per output frame);
// pitch 2.0 consumes two, pitch 0.5 one every other frame. Kept in the header
// so the mixer and the host tests share one definition and cannot drift.
static inline int audio_sfx_step_fp(int sample_rate, float pitch) {
    if (!(pitch > 0.0f))
        pitch = 1.0f; // also catches NaN
    int step = (int)((float)sample_rate / 44100.0f * pitch * 65536.0f + 0.5f);
    return step < 1 ? 1 : step; // a zero step would stick the voice
}

// A voice's playback position as 16.16 fixed-point, and its inverse (#1829).
// Both are 64-bit on purpose: `read_pos << 16` in a 32-bit int wraps negative
// the moment read_pos reaches 32768 — a sample longer than ~0.74s at 44.1kHz —
// after which read_pos never reaches num_samples and the voice loops
// out-of-bounds forever. Measured in the mixer: cardFan2.ogg is 33782 samples,
// and its voice cycled pos 10240 -> -24576 -> ... -> 28672 without ever ending.
// Kept in the header so the mixer and the host tests share one definition.
static inline long long audio_sfx_pos_fp(int read_pos) {
    return (long long)read_pos << 16;
}

static inline int audio_sfx_pos_samples(long long pos_fp) {
    return (int)(pos_fp >> 16);
}

// The SfxId → archive path table (#1549). It lives in the header, like the
// resample step below, so the loader and the host suite resolve the *same*
// mapping: a missing entry, or a copy-pasted one (chips2.ogg quietly pointing at
// chips1.ogg), is a failing host case instead of a silent no-sound in game.
// Returns NULL for an id outside the enum.
static inline const char *audio_sfx_path(int sfx_id) {
    switch (sfx_id) {
    case SFX_BUTTON:
        return "resources/sounds/button.ogg";
    case SFX_CANCEL:
        return "resources/sounds/cancel.ogg";
    case SFX_CARD_PLAY:
        return "resources/sounds/card1.ogg";
    case SFX_CARD_SLIDE:
        return "resources/sounds/cardSlide1.ogg";
    case SFX_CARD_FAN:
        return "resources/sounds/cardFan2.ogg";
    case SFX_CHIPS:
        return "resources/sounds/chips1.ogg";
    case SFX_CHIPS2:
        return "resources/sounds/chips2.ogg";
    case SFX_MULT_HIT:
        return "resources/sounds/multhit1.ogg";
    case SFX_COIN:
        return "resources/sounds/coin1.ogg";
    case SFX_TAROT:
        return "resources/sounds/tarot1.ogg";
    case SFX_TAROT2:
        return "resources/sounds/tarot2.ogg";
    case SFX_GLASS:
        return "resources/sounds/glass1.ogg";
    case SFX_GLASS2:
        return "resources/sounds/glass2.ogg";
    case SFX_GLASS3:
        return "resources/sounds/glass3.ogg";
    case SFX_GLASS4:
        return "resources/sounds/glass4.ogg";
    case SFX_GLASS5:
        return "resources/sounds/glass5.ogg";
    case SFX_GLASS6:
        return "resources/sounds/glass6.ogg";
    case SFX_GENERIC1:
        return "resources/sounds/generic1.ogg";
    case SFX_GONG:
        return "resources/sounds/gong.ogg";
    case SFX_WHOOSH:
        return "resources/sounds/whoosh1.ogg";
    case SFX_HIGHLIGHT:
        return "resources/sounds/highlight1.ogg";
    case SFX_SLICE:
        return "resources/sounds/slice1.ogg";
    case SFX_NEGATIVE:
        return "resources/sounds/negative.ogg";
    case SFX_HOLO:
        return "resources/sounds/holo1.ogg";
    case SFX_FOIL:
        return "resources/sounds/foil1.ogg";
    case SFX_POLYCHROME:
        return "resources/sounds/polychrome1.ogg";
    case SFX_GOLD_SEAL:
        return "resources/sounds/gold_seal.ogg";
    case SFX_WIN:
        return "resources/sounds/win.ogg";
    case SFX_EXPLOSION:
        return "resources/sounds/explosion1.ogg";
    case SFX_PAPER:
        return "resources/sounds/paper1.ogg";
    case SFX_CRUMPLE:
        return "resources/sounds/crumple1.ogg";
    }
    return NULL;
}

// Load all SFX OGGs from the archive (call once during init)
void audio_load_all_sfx();

// Play a SFX by type ID at the given volume (0.0 - 1.0)
void audio_play_sfx(int sfx_id, float volume);

// Play a SFX with a playback-rate multiplier (pitch): the reference's
// play_sound(sound, per, vol) `per` argument (misc_functions.lua:720).
// 1.0 = native rate, 0.5 = an octave down, 2.0 = an octave up. Clamped to
// [0.25, 4.0]; a non-positive or NaN pitch falls back to 1.0. (#1485)
void audio_play_sfx_pitched(int sfx_id, float volume, float pitch);

// #1964: shared body for both entry points above. `caller` is the emitter label
// (the caller's return address, formatted) — each public entry point reads it
// from its own frame, because a callee cannot recover it. Internal: callers
// outside src/audio.c use audio_play_sfx() or audio_play_sfx_pitched().
void audio_play_sfx_pitched_from(int sfx_id, float volume, float pitch, const char *caller);
