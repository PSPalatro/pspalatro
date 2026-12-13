#include "global.h"
#include "qa_input.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ─── QA scripted-input driver (PSP-288) ───────────────────────────────────
//
// Compiled in ONLY when PSP_LATRO_QA_INPUT is defined (make PSP_LATRO_QA_INPUT=1).
// Replays a qa_script.txt deterministically by OR-ing synthetic button bits
// into g_pad.Buttons immediately after hal_pad_read() — the same seam the analog
// stick already uses in input_update() (src/input.c), so every input zone sees
// scripted presses like real ones (edges, hold-repeats, all of it).
//
// Lives in input/qa_driver.c (#2251); this TU keeps only the two call sites
// (qa_input_init in input_init, qa_input_inject in input_update).
//
// Script format (one command per line; '#' comments and blank lines ignored):
//   <BUTTON> <frames>    hold BUTTON for <frames> emulated frames
//   IDLE <frames>        release everything for <frames> frames
//   WARP <stage>         debug_warp_to() once: MENU BLINDS INGAME SHOP GAME_OVER YOU_WIN
//
// Example:
//   WARP SHOP
//   IDLE 30
//   CROSS 2
//   IDLE 60
//
// Markers ([QA_SCRIPT] loader/injection events, [QA_STAGE] transitions) go to
// ms0:/PSP/GAME/PSPalatro/qa_markers.log via qa_log_line() — PPSSPP headless
// swallows guest stdout AND blocks memstick-root IO, so the future qa_case.sh
// runner greps that file instead. See src/qa_input.h.
#ifdef PSP_LATRO_QA_INPUT

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qa_input.h"

// Script + markers live in the PPSSPP game dir (ms0:/PSP/GAME/PSPalatro/) —
// verified empirically that this PPSSPP build (homebrew SDL/macOS) BLOCKS
// file IO at the memstick root, so the originally-specced ms0:/qa_script.txt
// / ms0:/qa_markers.log paths cannot work. Same dir as debug.log. The loader
// still tries SAVE_PATH and the memstick root as fallbacks (archive.c-style
// candidate list) so scripts placed at the spec'd location keep working on
// builds that do allow root access.
#define QA_MARKERS_PATH "ms0:/PSP/GAME/PSPalatro/qa_markers.log"
#define QA_MAX_STEPS 512

static const char *g_qa_script_paths[] = {
    "ms0:/PSP/GAME/PSPalatro/qa_script.txt", // game dir — works headless
    SAVE_PATH "qa_script.txt",               // save-data dir
    "ms0:/qa_script.txt",                    // approved-design path (root)
};

enum QaStepKind { QA_STEP_BUTTONS = 0, QA_STEP_WARP, QA_STEP_SEED };

typedef struct {
    uint8_t kind;
    uint8_t warp_stage; // enum GameStage value for QA_STEP_WARP
    uint16_t frames;    // hold length for QA_STEP_BUTTONS
    uint32_t buttons;
    uint32_t seed;       // seed value for QA_STEP_SEED (uint32_t — a uint16_t
                         // fields truncated 123456789 to 52501, silently)
    char seed_asked[24]; // the script's own text, so the marker can show
                         // asked-vs-applied and a truncation is visible
} QaStep;

static QaStep g_qa_steps[QA_MAX_STEPS];
static int g_qa_step_count;
static int g_qa_cur;
// Countdown for the current BUTTONS step. 0 means "no step in progress" — the
// next BUTTONS step seen starts fresh; >0 is frames remaining in the step.
static int g_qa_frames_left;
static FILE *g_qa_log;

void qa_log_line(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap); // best-effort stdout mirror (visible in GUI consoles)
    va_end(ap);

    if (!g_qa_log) {
        g_qa_log = fopen(QA_MARKERS_PATH, "a");
        if (!g_qa_log)
            return; // no memstick — markers disabled, injection still works
        setvbuf(g_qa_log, NULL, _IOLBF, 0);
    }

    va_start(ap, fmt);
    vfprintf(g_qa_log, fmt, ap);
    va_end(ap);
    fflush(g_qa_log); // crash-safe: runner may grep mid-run or after a crash
}

static uint32_t qa_button_from_name(const char *name) {
    if (!strcmp(name, "UP"))
        return PSP_CTRL_UP;
    if (!strcmp(name, "DOWN"))
        return PSP_CTRL_DOWN;
    if (!strcmp(name, "LEFT"))
        return PSP_CTRL_LEFT;
    if (!strcmp(name, "RIGHT"))
        return PSP_CTRL_RIGHT;
    if (!strcmp(name, "CROSS") || !strcmp(name, "X"))
        return PSP_CTRL_CROSS;
    if (!strcmp(name, "CIRCLE") || !strcmp(name, "O"))
        return PSP_CTRL_CIRCLE;
    if (!strcmp(name, "SQUARE"))
        return PSP_CTRL_SQUARE;
    if (!strcmp(name, "TRIANGLE"))
        return PSP_CTRL_TRIANGLE;
    if (!strcmp(name, "L"))
        return PSP_CTRL_LTRIGGER;
    if (!strcmp(name, "R"))
        return PSP_CTRL_RTRIGGER;
    if (!strcmp(name, "START"))
        return PSP_CTRL_START;
    if (!strcmp(name, "SELECT"))
        return PSP_CTRL_SELECT;
    return 0;
}

static int qa_stage_from_name(const char *name) {
    if (!strcmp(name, "MENU"))
        return GAME_STAGE_MENU;
    if (!strcmp(name, "BLINDS"))
        return GAME_STAGE_BLINDS;
    if (!strcmp(name, "INGAME"))
        return GAME_STAGE_INGAME;
    if (!strcmp(name, "SHOP"))
        return GAME_STAGE_SHOP;
    if (!strcmp(name, "GAME_OVER"))
        return GAME_STAGE_GAME_OVER;
    if (!strcmp(name, "YOU_WIN"))
        return GAME_STAGE_YOU_WIN;
    return -1;
}

void qa_input_init(void) {
    g_qa_step_count = 0;
    g_qa_cur = 0;
    g_qa_frames_left = 0;

    FILE *f = NULL;
    const char *script_path = g_qa_script_paths[0];
    for (size_t i = 0; i < sizeof(g_qa_script_paths) / sizeof(g_qa_script_paths[0]); i++) {
        f = fopen(g_qa_script_paths[i], "r");
        if (f) {
            script_path = g_qa_script_paths[i];
            break;
        }
    }
    if (!f) {
        qa_log_line("[QA_SCRIPT] no script found (tried %d paths, e.g. %s) — driver idle\n",
                    (int)(sizeof(g_qa_script_paths) / sizeof(g_qa_script_paths[0])), g_qa_script_paths[0]);
        return;
    }

    char line[128];
    while (g_qa_step_count < QA_MAX_STEPS && fgets(line, sizeof(line), f)) {
        char tok0[32] = "", tok1[32] = "";
        if (sscanf(line, "%31s %31s", tok0, tok1) != 2)
            continue; // blank line
        if (tok0[0] == '#')
            continue; // comment

        QaStep *s = &g_qa_steps[g_qa_step_count];
        memset(s, 0, sizeof(*s));

        if (!strcmp(tok0, "IDLE")) {
            s->kind = QA_STEP_BUTTONS;
            s->frames = (uint16_t)atoi(tok1);
        } else if (!strcmp(tok0, "WARP")) {
            int stage = qa_stage_from_name(tok1);
            if (stage < 0) {
                printf("[QA_SCRIPT] line skipped: unknown WARP stage '%s'\n", tok1);
                continue;
            }
            s->kind = QA_STEP_WARP;
            s->warp_stage = (uint8_t)stage;
        } else if (!strcmp(tok0, "SEED")) {
            // #2249: the value is recorded in run.seed (the real seed
            // authority game_start_run() hashes) AND applied now, so the
            // script text and the applied stream agree (asked-vs-applied in
            // the marker below). No stickiness needed beyond that: restarts
            // reseed nothing, so neither this value nor run.seed is clobbered
            // by a later WARP or menu route.
            s->kind = QA_STEP_SEED;
            s->seed = (uint32_t)strtoul(tok1, NULL, 10);
            strncpy(s->seed_asked, tok1, sizeof(s->seed_asked) - 1);
        } else {
            uint32_t btn = qa_button_from_name(tok0);
            if (!btn || !atoi(tok1)) {
                qa_log_line("[QA_SCRIPT] line skipped: bad command '%s %s'\n", tok0, tok1);
                continue;
            }
            s->kind = QA_STEP_BUTTONS;
            s->buttons = btn;
            s->frames = (uint16_t)atoi(tok1);
        }
        g_qa_step_count++;
    }
    fclose(f);

    qa_log_line("[QA_SCRIPT] loaded %d step(s) from %s\n", g_qa_step_count, script_path);
}

// Called from input_update() after hal_pad_read(): advances the script one
// frame and ORs the current step's buttons into g_pad. Deterministic: purely
// frame-count driven, no wall-clock time.
// Non-static (#2251): declared in qa_input.h, called from input_update().
void qa_input_inject(void) {
    while (g_qa_cur < g_qa_step_count) {
        QaStep *s = &g_qa_steps[g_qa_cur];

        if (s->kind == QA_STEP_SEED) {
            // #2249: record in run.seed (re-derived by game_start_run) and
            // apply now. Logs what was asked AND what was applied — truncating
            // 123456789 to 52501 once already cost a session, because the
            // marker only said what it did and nobody compared it to the script.
            strncpy(g_game_state.run.seed, s->seed_asked, sizeof(g_game_state.run.seed) - 1);
            g_game_state.run.seed[sizeof(g_game_state.run.seed) - 1] = '\0';
            game_util_rng_seed(s->seed);
            qa_log_line("[QA_SCRIPT] step %d/%d SEED asked=%s applied=%u\n", g_qa_cur + 1, g_qa_step_count,
                        s->seed_asked, (unsigned)s->seed);
            g_qa_cur++;
            continue;
        }
        if (s->kind == QA_STEP_WARP) {
            qa_log_line("[QA_SCRIPT] step %d/%d WARP stage=%d\n", g_qa_cur + 1, g_qa_step_count, (int)s->warp_stage);
            debug_warp_to((enum GameStage)s->warp_stage);
            g_qa_cur++;
            g_qa_frames_left = 0; // next BUTTONS step starts fresh
            continue;
        }

        if (g_qa_frames_left <= 0) {
            // Fresh step: begin its frame countdown (one log line per step).
            g_qa_frames_left = s->frames;
            qa_log_line("[QA_SCRIPT] step %d/%d buttons=0x%03x for %d frame(s)\n", g_qa_cur + 1, g_qa_step_count,
                        s->buttons, (int)s->frames);
        }

        g_pad.Buttons |= s->buttons;
        g_qa_frames_left--;
        if (g_qa_frames_left <= 0) {
            // Countdown elapsed (zero-frame steps like "IDLE 0" land here too):
            // this line is consumed — advance to the next one instead of
            // restarting it on the next call.
            g_qa_cur++;
            g_qa_frames_left = 0;
        }
        return;
    }

    // Script exhausted (or never loaded): release everything and stay idle.
    if (g_qa_cur == g_qa_step_count && g_qa_step_count > 0) {
        qa_log_line("[QA_SCRIPT] done\n");
        g_qa_cur++; // print the marker exactly once
    }
}

#endif // PSP_LATRO_QA_INPUT
