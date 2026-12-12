/* sfx_emitter.h — name the emitter of an SFX play (#1964).
 *
 * WHY THIS EXISTS
 * #1829 asked which call site fires a sound eight times on entering a hand, and
 * the answer took a long time to reach because the instrumentation could not
 * answer it. CHG-1927 logged __builtin_return_address(0) inside
 * audio_play_sfx_pitched. That is one address for every caller, because
 * audio_play_sfx is a thin wrapper whose call into audio_play_sfx_pitched is a
 * tail call — so inside the pitched function, level 0 is the *wrapper's* return
 * address. Measured on main: menu navigation playing two different sfx ids both
 * logged 0x0880A114, which addr2line resolves to src/audio.c, i.e. the wrapper.
 * __builtin_return_address(1) is worse: GCC constant-folds it to NULL across the
 * tail call, and -fno-omit-frame-pointer does not help.
 *
 * So the log looked like evidence and was not. An unsound attribution is worse
 * than none, because it reads as an answer.
 *
 * WHAT THIS FIXES
 * The address has to be read in the frame that HAS it — the entry point the
 * caller actually called. `sfx_emitter_label` must therefore be invoked from
 * audio_play_sfx and from audio_play_sfx_pitched, never from the shared body
 * underneath them. That is the whole defect: the reading was one frame too deep.
 *
 * WHY A HEADER
 * src/audio.c cannot be linked by a host suite (PSP headers, the Vorbis
 * decoder), so a test that reimplemented this would test a copy — and a copy is
 * how the original drifted from the truth in the first place. Putting the
 * formatting here means the shipped entry points and tests/unit/test_sfx_emitter_log.c
 * execute the same code. Keep it that way: if this grows a second copy, the
 * guarantee is gone.
 */

#ifndef SFX_EMITTER_H
#define SFX_EMITTER_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "debug_log.h"
#include "global.h"

/* Format the caller's return address into `buf` (>= 9 bytes).
 *
 * The value is formatted into a buffer rather than passed as a pointer because
 * debug_log_event's va_arg dispatch knows only _i, _f and _s; an address handed
 * over as anything else falls through to dbg_str, which would walk it as a
 * char* and read off the end.
 *
 * A macro, not an inline taking a depth: __builtin_return_address requires a
 * compile-time constant argument, so a variable depth does not compile. The
 * only depth any caller wants is 0 — the address of interest is always the
 * immediate caller's — and SFX_EMITTER_LABEL_AT lets a test demonstrate the old
 * arrangement (reading one frame too deep) without editing this file.
 */
#define SFX_EMITTER_LABEL_AT(buf, depth)                                                                               \
    do {                                                                                                               \
        void *sfx_emitter_ret_ = __builtin_return_address(depth);                                                      \
        snprintf((buf), sizeof(buf), "%08X", (unsigned)(uintptr_t)sfx_emitter_ret_);                                   \
    } while (0)

#define SFX_EMITTER_LABEL(buf) SFX_EMITTER_LABEL_AT(buf, 0)

/* The log line itself, so both entry points emit an identically-shaped record.
 * A change to one is a change to both. */
static inline void sfx_emitter_log(int sfx_id, const char *emitter) {
    debug_log_event(DBG_CAT_AUDIO, DBG_LVL_INFO, "sfx_play", "id_i", sfx_id, "emitter_s", emitter, "stg_i",
                    g_game_state.stage_state.stage, "sub_i", g_game_state.stage_state.sub_stage, NULL);
}

#endif /* SFX_EMITTER_H */