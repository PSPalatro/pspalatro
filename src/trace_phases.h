#ifndef TRACE_PHASES_H
#define TRACE_PHASES_H

// Opt-in phase tracing — the instrumentation deferred from #1350, landed for #1361.
//
// Why it exists: the #1350 fault — an unresolvable `runtime_png` wedging the draw frame —
// is invisible from outside. The harness only sees "no shutdown", which reads as a generic
// timeout, and the per-phase timings that already exist (`game_debug_tick_mark()` into
// `debug_log_frame_end()`) are emitted at frame *end*, which a wedged frame never reaches.
// One marker per phase transition names the stall point instead: a log whose last line is
// `phase flip_wait_begin` and which never reaches `flip_end` says the frame died waiting for
// vblank, which is what turned that fault into a concrete finding.
//
// Off by default and compiled out entirely. Without `-DTRACE_PHASES` this expands to
// nothing: no code, no symbol, no log line, so a release build is unaffected. Build a
// tracing binary with `make TRACE_PHASES=1 EBOOT.PBP` (the Makefile turns the variable into
// the define) — or add `-DTRACE_PHASES` yourself.
//
// Markers go through `DBG_CAT_FRAME`, which is part of `DBG_CAT_DEFAULT`, so they land in
// the guest `debug.log` (`ms0:/PSP/GAME/<DISC_ID>/debug.log`). That file is the only place
// a `ppsspp --headless --graphics=software` run can be read afterwards, so a marker that
// only reached stdout would be useless for exactly the faults this exists to localise.

#ifdef TRACE_PHASES

#include "global.h"
#include "debug_log.h"

#define TRACE_PHASE(name)                                                                                              \
    debug_log_event(DBG_CAT_FRAME, DBG_LVL_INFO, "phase", "name", (name), "frame_i", (int)g_game_counter, NULL)

#else

#define TRACE_PHASE(name) ((void)0)

#endif

#endif // TRACE_PHASES_H
