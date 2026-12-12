#pragma once

// ═════════════════════════════════════════════════════════════════════════════
//  dbg_mem.h — Memory tracking wrapper
//  ═════════════════════════════════════════════════════════════════════════════
//  Intercepts malloc/free/realloc via macros to track allocation counts,
//  total bytes allocated, and peak usage. Useful for detecting leaks and
//  monitoring heap pressure during development.
//
//  Define DBG_MEM_DISABLE to bypass tracking (release builds).
//  ═════════════════════════════════════════════════════════════════════════════

#include <stdlib.h>

// Tracking stats (extern, defined in dbg_mem.c)
extern volatile int g_dbg_mem_alloc_count;
extern volatile int g_dbg_mem_free_count;
extern volatile size_t g_dbg_mem_allocated;
extern volatile size_t g_dbg_mem_peak;

// Tracking entry points — file/line for future leak reporting
void *dbg_malloc(size_t size, const char *file, int line);
void dbg_free(void *ptr, const char *file, int line);
void *dbg_realloc(void *ptr, size_t size, const char *file, int line);

// Intercept allocators (disabled for release builds)
#ifndef DBG_MEM_DISABLE
#define malloc(s) dbg_malloc(s, __FILE__, __LINE__)
#define free(p) dbg_free(p, __FILE__, __LINE__)
#define realloc(p, s) dbg_realloc(p, s, __FILE__, __LINE__)
#endif
