// qa_input.h — QA scripted-input driver (PSP-288)
//
// Compiled in ONLY when PSP_LATRO_QA_INPUT is defined (make PSP_LATRO_QA_INPUT=1).
// Normal builds are bit-identical: the flag is off by default and everything
// below is #ifdef'd out otherwise.
//
// Two pieces (both live in input/qa_driver.c, #2251):
//   1. Script replay — a qa_script.txt of "<BUTTON> <frames>" lines (plus
//      IDLE/WARP verbs) OR-ed into g_pad.Buttons right after hal_pad_read()
//      every frame (see qa_input_inject, called from input_update()).
//   2. Greppable markers — every GAME_STAGE/SUBSTAGE change appends a
//      "[QA_STAGE] ..." line to ms0:/PSP/GAME/PSPalatro/qa_markers.log (see
//      qa_log_line). File-based because PPSSPP headless does NOT mirror guest
//      stdout into its console log — the future qa_case.sh runner greps this
//      file instead.
#pragma once

#ifdef PSP_LATRO_QA_INPUT

// Load ms0:/qa_script.txt (called from input_init()).
void qa_input_init(void);

// Advance the script one frame; OR the current step's buttons into g_pad
// (called from input_update() right after hal_pad_read(), same seam as the
// analog-stick injection, so synthetic presses register as fresh edges).
void qa_input_inject(void);

// Append one formatted marker line to ms0:/qa_markers.log (lazy-open,
// append-only, flushed immediately) and mirror it to stdout. Thread-unsafe
// by design — game loop is single-threaded.
void qa_log_line(const char *fmt, ...);

#endif // PSP_LATRO_QA_INPUT
