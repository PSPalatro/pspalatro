// debug_log_internal.h — internal seam shared across the debug_log TU family
//
// debug_log.c (core) owns the ring-buffer/flush machinery and the line
// construction primitives.  The per-category convenience loggers live in
// sibling TUs (debug_log_cats.c, debug_log_render.c) and build on the
// primitives declared here; the core's g_dbg struct stays private, so the
// siblings reach logger state only through the accessor functions below.
//
// This is NOT the public API — public entry points live in debug_log.h.

#pragma once

#include <stdbool.h>
#include <stdint.h>

// ─── State gates (g_dbg accessors, implemented in debug_log.c) ───────────────

// True once debug_log_init() has run (and not yet shut down).
bool dbg_is_initialized(void);

// True when the logger is initialized AND the given category bit is set —
// equivalent to the old `if (!g_dbg.initialized) return;
// if (!(g_dbg.categories & cat)) return;` pair used by every gated logger.
bool dbg_cat_enabled(uint32_t cat);

// Record the current frame number (written into every subsequent line).
void dbg_set_current_frame(uint32_t frame_num);

// Tick the memory-log throttle.  Returns true once every 60 calls, at which
// point the caller emits a memory snapshot; false otherwise.
bool dbg_mem_throttle_tick(void);

// ─── Line construction primitives (implemented in debug_log.c) ───────────────
// Same semantics as the pre-split statics: dbg_begin starts a JSON object
// with the common fields (t/f/l/e), dbg_str/dbg_int/dbg_dbl/dbg_bool append
// key-value pairs, dbg_end closes the object and emits the completed line.

void dbg_begin(uint32_t cat, int level, const char *event_type);
void dbg_str(const char *key, const char *val);
void dbg_int(const char *key, int64_t val);
void dbg_dbl(const char *key, double val);
void dbg_bool(const char *key, bool val);
void dbg_end(void);

// ─── Screen-root provider (UI snapshot decoupling, #1068) ────────────────────
// The render snapshot walks the live UI trees to report overlaps.  To keep the
// logger out of the UI module's screen-root bookkeeping (and its internal
// header), the UI layer registers a provider that, given the current GameStage,
// fills roots_out[] with the active screen-root pointers and sets *n_out.  The
// logger calls dbg_get_screen_roots() instead of externing UI globals.
//
// struct UINode is only forward-declared here; the logger reads node geometry
// through the full type, which it obtains from ui.h — never from ui_screens.h.
struct UINode;
typedef void (*dbg_screen_roots_fn)(int stage, struct UINode **roots_out, int *n_out);

// Register the UI layer's root provider (idempotent).
void dbg_set_screen_roots_provider(dbg_screen_roots_fn fn);

// Fill roots_out[] with the active screen roots for the stage.  Returns the
// number of roots placed (0 if no provider is registered or none apply).
int dbg_get_screen_roots(int stage, struct UINode **roots_out);
