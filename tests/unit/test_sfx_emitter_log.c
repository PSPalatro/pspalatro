/* #1964: the sfx_play emitter log must NAME the emitter, not one address for
 * every call site.
 *
 * The defect this exists to catch
 * ------------------------------
 * CHG-1927 logged __builtin_return_address(0) inside audio_play_sfx_pitched.
 * That cannot distinguish emitters: audio_play_sfx is a thin wrapper whose call
 * into audio_play_sfx_pitched is a TAIL CALL, so inside the pitched function
 * level 0 is the *wrapper's own* return address — identical for all 158 direct
 * call sites. Measured on main before this change: menu navigation playing two
 * different sfx ids both logged 0x0880A114, which addr2line resolves to
 * src/audio.c, i.e. the wrapper, not the emitter. Level 1 is worse: GCC
 * constant-folds it to NULL across the tail call.
 *
 * So the instrumentation looked like evidence and was not, which is what made
 * #1829 take as long as it did.
 *
 * How this is testable without a PSP
 * ---------------------------------
 * src/audio.c cannot be linked by a host suite (PSP headers, the Vorbis
 * decoder), and no test target links it. So rather than reimplement the label —
 * which would be a copy, and a copy is how the original drifted from the truth —
 * the format lives in src/sfx_emitter.h and BOTH the shipped entry points and
 * this file use it. The property under test is therefore exercised with the real
 * code, not a paraphrase of it.
 *
 * The structural claim being tested: an emitter label read in the frame that has
 * the caller's return address differs per call site; the same label read one
 * frame deeper does not. Both halves are asserted here, and the second is the
 * control — it is what the shipped code used to do.
 */

#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdarg.h>

#include "global.h"
#include "audio_api.h"

/* ── the sink the shipped sfx_emitter_log() writes to ──────────────────────
 * The real debug_log_event reaches PSP kernel and debug_state_dump state, so
 * this stands in for it and records exactly what audio.c passes: the sfx id and
 * the emitter label. */
#define MAX_LOG 64
static struct {
    int id;
    char emitter[32];
} g_log[MAX_LOG];
static int g_log_count;

void debug_log_event(uint32_t cat, int level, const char *event_type, ...) {
    (void)cat;
    (void)level;
    if (!event_type || strcmp(event_type, "sfx_play") != 0)
        return;
    if (g_log_count >= MAX_LOG)
        return;

    int id = -1;
    int stage = 0, sub = 0;
    char emitter[32] = "";
    const char *key;
    va_list args;
    va_start(args, event_type);
    while ((key = va_arg(args, const char *)) != NULL) {
        size_t klen = strlen(key);
        if (klen >= 2 && strcmp(key + klen - 2, "_i") == 0) {
            /* Read by key name, not into one shared int: the shipped call logs
             * id_i, stg_i and sub_i, and a single variable would end up holding
             * whichever came last. That is a bug in this harness, not in the
             * product — but it hid the id for a while, so the read is explicit. */
            int val = va_arg(args, int);
            if (strcmp(key, "id_i") == 0)
                id = val;
            else if (strcmp(key, "stg_i") == 0)
                stage = val;
            else if (strcmp(key, "sub_i") == 0)
                sub = val;
        } else if (klen >= 2 && strcmp(key + klen - 2, "_s") == 0) {
            const char *v = va_arg(args, const char *);
            snprintf(emitter, sizeof(emitter), "%s", v ? v : "(null)");
        }
    }
    va_end(args);
    (void)stage;
    (void)sub;

    g_log[g_log_count].id = id;
    snprintf(g_log[g_log_count].emitter, sizeof(g_log[g_log_count].emitter), "%s", emitter);
    g_log_count++;
}

/* ── the shipped label format, and the log line ──────────────────────────── */
#include "sfx_emitter.h"

/* sfx_emitter_log reads the stage for context, so g_game_state must exist. The
 * real definition lives in game_state.c; this suite links neither, and the two
 * fields it touches are the only ones read before the log line. */
struct GameState g_game_state;

/* ── two arrangements of the same call, to compare ────────────────────────── */

/* FIXED arrangement: the wrapper reads the address in ITS OWN frame and passes
 * it down — structurally what src/audio.c now does. */
__attribute__((noinline)) static void body_with_label(int id, const char *emitter) {
    sfx_emitter_log(id, emitter);
}

__attribute__((noinline)) static void wrapper_fixed(int id) {
    char emitter[16];
    SFX_EMITTER_LABEL(emitter);
    body_with_label(id, emitter);
}

/* PRE-FIX arrangement: the label is read inside the shared body, one frame too
 * deep. This is the defect, kept here so the control is executable rather than
 * asserted — the wrapper's own address comes back for every caller, which is
 * what 0x0880A114 was. */
__attribute__((noinline)) static void body_reading_too_deep(int id) {
    char emitter[16];
    SFX_EMITTER_LABEL(emitter);
    sfx_emitter_log(id, emitter);
}

__attribute__((noinline)) static void wrapper_prefix(int id) {
    body_reading_too_deep(id);
}

/* three distinct emitters, each its own noinline function so each has a distinct
 * return address — the property the wrapper version destroyed */
__attribute__((noinline)) static void emitter_menu_button(void) {
    wrapper_fixed(SFX_BUTTON);
}
__attribute__((noinline)) static void emitter_card_fan(void) {
    wrapper_fixed(SFX_CARD_FAN);
}
__attribute__((noinline)) static void emitter_card_slide(void) {
    wrapper_fixed(SFX_CARD_SLIDE);
}

__attribute__((noinline)) static void pre_emitter_menu(void) {
    wrapper_prefix(SFX_BUTTON);
}
__attribute__((noinline)) static void pre_emitter_fan(void) {
    wrapper_prefix(SFX_CARD_FAN);
}
__attribute__((noinline)) static void pre_emitter_slide(void) {
    wrapper_prefix(SFX_CARD_SLIDE);
}

static int failures;
static void check(int cond, const char *what) {
    printf("  %s %s\n", cond ? "ok  " : "FAIL", what);
    if (!cond)
        failures++;
}

static void reset(void) {
    g_log_count = 0;
    memset(g_log, 0, sizeof(g_log));
}

int main(void) {
    printf("── sfx emitter log names its emitter (#1964) ──\n\n");

    /* 1. THE FIX: three different call sites must produce three different
     *    labels. On the pre-fix arrangement these are all identical. */
    reset();
    emitter_menu_button();
    emitter_card_fan();
    emitter_card_slide();
    check(g_log_count == 3, "three plays reached the log sink");
    for (int i = 0; i < g_log_count; i++)
        printf("       [%d] id=%d emitter=%s\n", i, g_log[i].id, g_log[i].emitter);

    check(strcmp(g_log[0].emitter, g_log[1].emitter) != 0,
          "two different emitters are labelled differently (the #1964 defect)");
    check(strcmp(g_log[1].emitter, g_log[2].emitter) != 0,
          "SFX_CARD_FAN and SFX_CARD_SLIDE are told apart — #1829's premise");
    check(strcmp(g_log[0].emitter, g_log[1].emitter) != 0 && strcmp(g_log[0].emitter, g_log[2].emitter) != 0,
          "all three labels are distinct, not merely the first two");

    /* 2. THE CONTROL: the pre-fix arrangement — label read one frame too deep —
     *    must collapse to a single address for every caller. This is the
     *    measured 0x0880A114 behaviour. If this ever stops holding, the control
     *    is no longer testing the defect and the suite above proves nothing. */
    reset();
    pre_emitter_menu();
    pre_emitter_fan();
    pre_emitter_slide();
    for (int i = 0; i < g_log_count; i++)
        printf("       pre-fix [%d] id=%d emitter=%s\n", i, g_log[i].id, g_log[i].emitter);
    check(g_log_count == 3, "control: three pre-fix plays reached the sink");
    check(strcmp(g_log[0].emitter, g_log[1].emitter) == 0 && strcmp(g_log[1].emitter, g_log[2].emitter) == 0,
          "CONTROL: reading one frame too deep gives all callers the SAME label");

    /* 3. A site is stable, or the label is noise rather than evidence. */
    reset();
    emitter_card_fan();
    emitter_menu_button();
    emitter_card_fan();
    check(strcmp(g_log[0].emitter, g_log[2].emitter) == 0, "the same emitter is labelled identically across calls");

    /* 4. No placeholder: a constant-folded __builtin_return_address(1) logged
     *    0x00000000 on main, so an all-zero or empty label is the old failure. */
    int placeholder = 0;
    for (int i = 0; i < g_log_count; i++) {
        const char *e = g_log[i].emitter;
        int all_zero = 1;
        for (const char *p = e; *p; p++)
            if (*p != '0')
                all_zero = 0;
        if (e[0] == '\0' || all_zero || strcmp(e, "(null)") == 0)
            placeholder = 1;
    }
    check(!placeholder, "no label is empty, null or all-zero");

    /* 5. The sfx id still reaches the log — the label must not have displaced it. */
    check(g_log[0].id == SFX_CARD_FAN && g_log[1].id == SFX_BUTTON, "the sfx id is logged alongside the emitter");

    /* 6. THE PREMISE of #1829, asserted so it cannot rot: the fan is NOT id 3.
     *    If the enum order changes, the misattribution becomes possible again. */
    check(SFX_CARD_SLIDE == 3, "SFX_CARD_SLIDE is enum 3 — what the player's log named");
    check(SFX_CARD_FAN == 4, "SFX_CARD_FAN is enum 4 — NOT what the player's log named");

    printf("\n");
    if (failures) {
        printf("FAIL: %d check(s)\n", failures);
        printf("hint: if every emitter is one address, the label is being read inside\n"
               "the shared body. audio_play_sfx tail-calls audio_play_sfx_pitched, so\n"
               "__builtin_return_address(0) there is the wrapper's own address for all\n"
               "158 call sites (#1964). Read it in the entry point instead.\n");
        return 1;
    }
    printf("OK: sfx emitter log names its emitter\n");
    return 0;
}