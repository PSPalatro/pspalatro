#include "global.h"
// ═════════════════════════════════════════════════════════════════════════════
//  dbg_mem.c — Memory tracking implementation
//  ═════════════════════════════════════════════════════════════════════════════
//  Tracks all malloc/free/realloc calls when DBG_MEM_DISABLE is not defined.
//  Stats are read by the debug overlay in draw_core.c.
//
//  NOTE: This file undefines the tracking macros so it can call the real
//  allocators. It must be included AFTER global.h in the unity build.
//  ═════════════════════════════════════════════════════════════════════════════

// Undefine tracking macros to access real malloc/free/realloc
#ifdef malloc
#undef malloc
#endif
#ifdef free
#undef free
#endif
#ifdef realloc
#undef realloc
#endif

#include <stdlib.h>

// Tracking state
volatile int g_dbg_mem_alloc_count = 0;
volatile int g_dbg_mem_free_count = 0;
volatile size_t g_dbg_mem_allocated = 0;
volatile size_t g_dbg_mem_peak = 0;

void *dbg_malloc(size_t size, const char *file, int line) {
    (void)file;
    (void)line; // reserved for future leak-report use
    void *p = malloc(size);
    if (p) {
        g_dbg_mem_alloc_count++;
        g_dbg_mem_allocated += size;
        if (g_dbg_mem_allocated > g_dbg_mem_peak)
            g_dbg_mem_peak = g_dbg_mem_allocated;
    }
    return p;
}

void dbg_free(void *ptr, const char *file, int line) {
    (void)file;
    (void)line;
    if (ptr) {
        g_dbg_mem_free_count++;
        // NOTE: we don't know the allocation size here, so allocated
        // bytes remain at the peak — that's conservative and correct.
        free(ptr);
    }
}

void *dbg_realloc(void *ptr, size_t size, const char *file, int line) {
    (void)file;
    (void)line;
    // realloc(NULL, size) acts like malloc — our macro-free code
    // calls real realloc which handles this correctly.
    void *p = realloc(ptr, size);
    if (p && size > 0) {
        g_dbg_mem_alloc_count++;
        // Conservative: track the new size. If ptr was non-NULL,
        // we'd ideally subtract the old size, but we don't track it.
        g_dbg_mem_allocated += size;
        if (g_dbg_mem_allocated > g_dbg_mem_peak)
            g_dbg_mem_peak = g_dbg_mem_allocated;
    }
    return p;
}

// ─── Restore the tracking macros for the unity build ────────────────────────
// This file is #included into main.c (unity TU). Its #undefs above are
// required so the function bodies above call the REAL allocators, but they
// would otherwise leak into every file that follows in the TU — silently
// disabling malloc tracking in the shipped EBOOT (the debug overlay then
// shows ALLOC/PEAK stuck at 0). dbg_mem.h is #pragma once, so re-declaring
// the macros here is the only place they can come back.
#ifndef DBG_MEM_DISABLE
#define malloc(s) dbg_malloc(s, __FILE__, __LINE__)
#define free(p) dbg_free(p, __FILE__, __LINE__)
#define realloc(p, s) dbg_realloc(p, s, __FILE__, __LINE__)
#endif
