// debug_log.c — Structured JSONL logging for AI-readable game traces
//
// Core TU of the debug logger (#1068): ring buffer, batch flush, and the
// line-construction primitives.  The per-category convenience loggers live
// in sibling TUs — debug_log_cats.c (frame/stage/input/economy/card/scoring/
// joker/shop/boss/memory/state/init/screenshot) and debug_log_render.c
// (render snapshot, the only logger that touches UI internals) — and build
// on the primitives declared in debug_log_internal.h.
//
// Outputs one JSON object per line to a file on the Memory Stick.
// Uses a stack buffer (4KB) for line construction, flushed to file
// periodically (every 16 lines) or on shutdown.  A ring buffer retains
// the last 512 events for crash dump via debug_log_dump_ring().
//
// ponytail: stack-only buffer, no heap allocation.  File I/O uses sceIo
// direct PSP file operations.  Ring buffer statically sized at 512
// entries (~48KB RSS worst-case).  Add dynamic sizing when log density
// exceeds this on long runs.

#include "global.h"
#include "debug_log.h"
#include "debug_log_internal.h"
#include "hal/hal_rtc.h"

#ifndef HOST_TEST
#include <pspiofilemgr.h>
#include <pspkernel.h>
#include <psprtc.h>
#endif

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>

// ─── Config ──────────────────────────────────────────────────────────────────
#define LOG_BUF_SIZE 4096    // line construction buffer
#define OUT_BUF_SIZE 4096    // batch output buffer (lines accumulate before sceIoWrite)
#define FLUSH_INTERVAL 16    // flush after every N log lines

// ─── Internal state ──────────────────────────────────────────────────────────
static struct {
    // File handle (0 = stdout mode)
    int fd;

    // Category bitmask
    uint32_t categories;

    // Line construction buffer
    char buf[LOG_BUF_SIZE];
    int buf_pos;

    // Batch output buffer — completed lines accumulate here and are written
    // to the file in one sceIoWrite every FLUSH_INTERVAL lines (or on an
    // explicit flush). Content is identical; only the write cadence changes.
    char out[OUT_BUF_SIZE];
    int out_pos;

    // Flush counter
    int lines_since_flush;
    int total_lines;

    // Frame tracking
    uint32_t current_frame;

#ifdef DEBUG
    // Ring buffer (circular, overwrites oldest) — crash-dump trace for
    // debug builds only; 128 KB of .bss dropped from release builds.
    char ring[DBG_RING_SIZE][256];
    int ring_head;  // next write position
    int ring_count; // number of entries
    bool ring_full;
#endif

    // Memory logging throttle
    int frames_since_mem_log;

    // Init flag
    bool initialized;
} g_dbg;

// ─── Helpers ─────────────────────────────────────────────────────────────────

static inline void dbg_putc(char c) {
    if (g_dbg.buf_pos < LOG_BUF_SIZE - 1)
        g_dbg.buf[g_dbg.buf_pos++] = c;
}

static inline void dbg_puts(const char *s) {
    while (*s && g_dbg.buf_pos < LOG_BUF_SIZE - 1)
        g_dbg.buf[g_dbg.buf_pos++] = *s++;
}

static inline void dbg_putint(int64_t v) {
    char tmp[24];
    int n = snprintf(tmp, sizeof(tmp), "%lld", (long long)v);
    for (int i = 0; i < n && g_dbg.buf_pos < LOG_BUF_SIZE - 1; i++)
        g_dbg.buf[g_dbg.buf_pos++] = tmp[i];
}

static inline void dbg_putdouble(double v) {
    char tmp[32];
    int n = snprintf(tmp, sizeof(tmp), "%.2f", v);
    for (int i = 0; i < n && g_dbg.buf_pos < LOG_BUF_SIZE - 1; i++)
        g_dbg.buf[g_dbg.buf_pos++] = tmp[i];
}

// JSON-string-escape a string (just quotes, backslashes, control chars)
static void dbg_put_json_str(const char *s) {
    dbg_putc('"');
    while (*s) {
        char c = *s;
        if (c == '"' || c == '\\') {
            dbg_putc('\\');
            dbg_putc(c);
        } else if (c == '\n') {
            dbg_puts("\\n");
        } else if (c == '\t') {
            dbg_puts("\\t");
        } else if ((unsigned char)c < 0x20) { /* skip control chars */
        } else
            dbg_putc(c);
        s++;
    }
    dbg_putc('"');
}

// Emit a JSON boolean key-value pair
void dbg_bool(const char *key, bool val) {
    dbg_puts(",");
    dbg_put_json_str(key);
    dbg_putc(':');
    dbg_puts(val ? "true" : "false");
}

// ─── I/O primitives (PSP sceIo or host stdout) ───────────────────────────────

// Write the batch buffer to file (or stdout)
static void dbg_flush_buf(void) {
    if (g_dbg.out_pos == 0)
        return;

#ifndef HOST_TEST
    if (g_dbg.fd > 0) {
        sceIoWrite(g_dbg.fd, g_dbg.out, g_dbg.out_pos);
    } else
#endif
    {
        fwrite(g_dbg.out, 1, g_dbg.out_pos, stdout);
        fflush(stdout);
    }

    g_dbg.out_pos = 0;
}

// Flush file buffers — sceIo on PSP doesn't have fd-based sync,
// so we just close & reopen to force flush.  For now, rely on
// periodic buffer flush + close-on-shutdown.
// ponytail: skip fsync; sceIoWrite flushes on close.  Add explicit
// flush if data loss becomes an issue in emulator.
static void dbg_sync(void) {
    // PSP sceIo doesn't provide fd-based sync; buffer flush is sufficient.
}

// Write a complete log line (JSON already built in buf, ends with '\n').
// Lines ACCUMULATE in the batch buffer — sceIoWrite runs only when
// FLUSH_INTERVAL lines are pending, the batch buffer is nearly full, or an
// explicit flush point fires (debug_log_flush / debug_log_shutdown).
static void dbg_emit_line(void) {
    dbg_putc('\n');

#ifdef DEBUG
    // Copy to ring buffer (debug builds only — see struct g_dbg)
    int len = g_dbg.buf_pos;
    if (len > 255)
        len = 255;
    memcpy(g_dbg.ring[g_dbg.ring_head], g_dbg.buf, (size_t)len);
    g_dbg.ring[g_dbg.ring_head][len] = '\0';
    g_dbg.ring_head = (g_dbg.ring_head + 1) % DBG_RING_SIZE;
    if (!g_dbg.ring_full && g_dbg.ring_count < DBG_RING_SIZE) {
        g_dbg.ring_count++;
    }
    if (g_dbg.ring_head == 0)
        g_dbg.ring_full = true;
#endif

    g_dbg.lines_since_flush++;
    g_dbg.total_lines++;

    // Append the completed line to the batch buffer. A single line can be up
    // to LOG_BUF_SIZE-1 bytes, so flush first if it would not fit — content
    // is never dropped, long lines just trigger an earlier write.
    if (g_dbg.buf_pos > OUT_BUF_SIZE - g_dbg.out_pos)
        dbg_flush_buf();
    memcpy(g_dbg.out + g_dbg.out_pos, g_dbg.buf, (size_t)g_dbg.buf_pos);
    g_dbg.out_pos += g_dbg.buf_pos;

    // Periodic write to disk: every FLUSH_INTERVAL lines, or early when the
    // batch buffer is nearly full (adapts the cadence, never the content).
    if (g_dbg.lines_since_flush >= FLUSH_INTERVAL || g_dbg.out_pos > OUT_BUF_SIZE - 512) {
        dbg_flush_buf();
        g_dbg.lines_since_flush = 0;
        dbg_sync();
    }
}

// ─── Log line construction ───────────────────────────────────────────────────

// Start a JSON object, write common fields (tick, frame, level, cat, event)
void dbg_begin(uint32_t cat, int level, const char *event_type) {
    (void)cat;
    g_dbg.buf_pos = 0;

    // Timestamp in milliseconds (converted from RTC tick)
    uint64_t tick_ms = 0;
#ifndef HOST_TEST
    {
        uint64_t tick;
        uint32_t res = 1000000; // default; actual fetched below
        hal_rtc_get_tick(&tick);
        hal_rtc_get_tick_resolution(&res);
        uint64_t hz = res ? res : 1000;
        tick_ms = tick * 1000 / hz;
    }
#else
    tick_ms = (uint64_t)g_dbg.total_lines * 16; // approximate 60fps
#endif

    // ponytail: compact key names to save log space — single char keys
    // for common fields: t=timestamp_ms, f=frame, l=level, e=event_type
    dbg_putc('{');
    dbg_put_json_str("t");
    dbg_putc(':');
    dbg_putint((int64_t)tick_ms);
    dbg_puts(",");
    dbg_put_json_str("f");
    dbg_putc(':');
    dbg_putint((int64_t)g_dbg.current_frame);
    dbg_puts(",");
    dbg_put_json_str("l");
    dbg_putc(':');
    dbg_putint(level);
    dbg_puts(",");
    dbg_put_json_str("e");
    dbg_putc(':');
    dbg_put_json_str(event_type ? event_type : "?");
}

// Append a JSON key-value pair (string value)
void dbg_str(const char *key, const char *val) {
    dbg_puts(",");
    dbg_put_json_str(key);
    dbg_putc(':');
    dbg_put_json_str(val ? val : "null");
}

// Append a JSON key-value pair (int value)
void dbg_int(const char *key, int64_t val) {
    dbg_puts(",");
    dbg_put_json_str(key);
    dbg_putc(':');
    dbg_putint(val);
}

// Append a JSON key-value pair (double value)
void dbg_dbl(const char *key, double val) {
    dbg_puts(",");
    dbg_put_json_str(key);
    dbg_putc(':');
    dbg_putdouble(val);
}

// End JSON object and emit
void dbg_end(void) {
    dbg_putc('}');
    dbg_emit_line();
}

// ─── State gates (debug_log_internal.h) ──────────────────────────────────────

bool dbg_is_initialized(void) {
    return g_dbg.initialized;
}

bool dbg_cat_enabled(uint32_t cat) {
    return g_dbg.initialized && (g_dbg.categories & cat);
}

void dbg_set_current_frame(uint32_t frame_num) {
    g_dbg.current_frame = frame_num;
}

bool dbg_mem_throttle_tick(void) {
    g_dbg.frames_since_mem_log++;
    if (g_dbg.frames_since_mem_log >= 60) {
        g_dbg.frames_since_mem_log = 0;
        return true;
    }
    return false;
}

// ─── Screen-root provider (set by the UI layer, #1068) ───────────────────────
static dbg_screen_roots_fn g_screen_roots_provider = NULL;

void dbg_set_screen_roots_provider(dbg_screen_roots_fn fn) {
    g_screen_roots_provider = fn;
}

int dbg_get_screen_roots(int stage, struct UINode **roots_out) {
    if (!g_screen_roots_provider)
        return 0;
    int n = 0;
    g_screen_roots_provider(stage, roots_out, &n);
    return n;
}

// ─── Public API ──────────────────────────────────────────────────────────────

#ifndef HOST_TEST
static int dbg_path_exists(const char *p) {
    int fd = sceIoOpen(p, PSP_O_RDONLY, 0);
    if (fd < 0)
        return 0;
    sceIoClose(fd);
    return 1;
}
#endif

// #2817: pick the log's file name. Pure and injectable so a host suite can pin it:
// the property that matters is WHICH name is used next, and that is invisible to
// any assertion that only looks at the file's contents. Boot 1 takes the base
// name, boot 2 `_1`, and so on to `_9`, which is then reused — a crash's log
// survives the relaunch that follows it, which is what destroyed three hardware
// investigations in a row.
int dbg_pick_log_path(const char *path, int base_exists, int (*exists)(const char *), char *out, int out_sz) {
    if (out_sz <= 0)
        return 0;
    snprintf(out, (size_t)out_sz, "%s", path);
    if (!base_exists)
        return 0;
    char base[128];
    snprintf(base, sizeof(base), "%s", path);
    char *dot = strrchr(base, '.');
    if (dot)
        *dot = '\0';
    for (int n = 1; n <= 9; n++) {
        snprintf(out, (size_t)out_sz, "%s_%d.log", base, n);
        if (n == 9 || !exists(out))
            return n; // 9 is the cap: reused rather than growing without bound
    }
    return 9;
}

bool debug_log_init(const char *path, uint32_t categories) {
    memset(&g_dbg, 0, sizeof(g_dbg));
    g_dbg.categories = categories;
    g_dbg.fd = 0;

#ifndef HOST_TEST
    if (path) {
        // #2817: keep the PREVIOUS sessions. Every boot truncated the same
        // version-named file, so a crash's log was destroyed by the relaunch that
        // followed it — three hardware investigations in a row read a later
        // session and reported the wrong screen. Take the first free suffix and
        // cap it, so a crash log survives the boot after it.
        static char chosen[128];
        int probe = sceIoOpen(path, PSP_O_RDONLY, 0);
        const int base_exists = (probe >= 0);
        if (base_exists)
            sceIoClose(probe);
        dbg_pick_log_path(path, base_exists, dbg_path_exists, chosen, (int)sizeof(chosen));
        g_dbg.fd = sceIoOpen(chosen, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (g_dbg.fd <= 0) // last resort: the plain name
            g_dbg.fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    }
#endif

    if (g_dbg.fd <= 0) {
        // Fallback to stdout
        g_dbg.fd = 0;
    }

    g_dbg.initialized = true;
    g_dbg.current_frame = 0;

    // Log build version as first line — tells us which code is running
    dbg_begin(DBG_CAT_INIT, DBG_LVL_INFO, "version");
    dbg_str("v", "pspalatro_" GIT_VERSION);
    dbg_str("dbg", "render_b3");
    dbg_str("built", __DATE__ " " __TIME__);
    dbg_end();

    debug_log_init_step("debug_log_init", true);

#ifdef HOST_TEST
    return true; // stdout is the host's intended sink
#else
    return g_dbg.fd > 0; // false: the path did not open, output goes to stdout
#endif
}

void debug_log_shutdown(void) {
    if (!g_dbg.initialized)
        return;

    debug_log_init_step("debug_log_shutdown", true);
    dbg_flush_buf();
    dbg_sync();

#ifndef HOST_TEST
    if (g_dbg.fd > 0) {
        sceIoClose(g_dbg.fd);
    }
#endif

    g_dbg.fd = 0;
    g_dbg.initialized = false;
}

void debug_log_flush(void) {
    dbg_flush_buf();
    dbg_sync();
}

void debug_log_event(uint32_t cat, int level, const char *event_type, ...) {
    if (!g_dbg.initialized)
        return;
    if (!(g_dbg.categories & cat))
        return;

    dbg_begin(cat, level, event_type);

    va_list args;
    va_start(args, event_type);

    // Process key-value pairs: key (string), then value (string, int, or double)
    // Value type is inferred by suffix: _i = int, _f = double, _s = string (default)
    const char *key;
    while ((key = va_arg(args, const char *)) != NULL) {
        size_t klen = strlen(key);
        if (klen > 2 && key[klen - 2] == '_' && key[klen - 1] == 'i') {
            // Integer value — strip _i suffix
            int val = va_arg(args, int);
            char short_key[64];
            int n = (int)(klen - 2);
            if (n > 63)
                n = 63;
            memcpy(short_key, key, (size_t)n);
            short_key[n] = '\0';
            dbg_int(short_key, (int64_t)val);
        } else if (klen > 2 && key[klen - 2] == '_' && key[klen - 1] == 'f') {
            // Double value — strip _f suffix
            double val = va_arg(args, double);
            char short_key[64];
            int n = (int)(klen - 2);
            if (n > 63)
                n = 63;
            memcpy(short_key, key, (size_t)n);
            short_key[n] = '\0';
            dbg_dbl(short_key, val);
        } else if (klen > 2 && key[klen - 2] == '_' && key[klen - 1] != 's') {
            // #2817: an UNKNOWN suffix used to fall into the string branch, so
            // `buttons_u` read an int as a char* and printf'd a wild pointer —
            // a crash on the first button press, on hardware only, because the
            // emulator's memory layout happened to survive the deref. A suffix
            // that is not `_s` is now read as an int, which is what a caller
            // writing one almost certainly meant, and it cannot crash.
            int val = va_arg(args, int);
            char short_key[64];
            int n = (int)(klen - 2);
            if (n > 63)
                n = 63;
            memcpy(short_key, key, (size_t)n);
            short_key[n] = '\0';
            dbg_int(short_key, (int64_t)val);
        } else {
            // String value
            const char *val = va_arg(args, const char *);
            dbg_str(key, val);
        }
    }

    va_end(args);
    dbg_end();
}

#ifdef DEBUG
// Crash-dump trace — debug builds only (ring lives under #ifdef DEBUG)
void debug_log_dump_ring(void) {
    fprintf(stderr, "\n=== DEBUG LOG RING DUMP (%d entries) ===\n", g_dbg.ring_count);

    int start = g_dbg.ring_full ? g_dbg.ring_head : 0;
    int count = g_dbg.ring_count;

    for (int i = 0; i < count; i++) {
        int idx = (start + i) % DBG_RING_SIZE;
        fprintf(stderr, "%s\n", g_dbg.ring[idx]);
    }

    fprintf(stderr, "=== END RING DUMP ===\n");
    fflush(stderr);
}
#endif
