#pragma once

#include <stdbool.h>

// ============================================================================
//  Lazy texture / one-shot init — the single memoisation mechanism
// ============================================================================
//  Replaces the per-site ad-hoc guards that were scattered across the draw and
//  UI code: an int flag (`g_shop_tex_inited`, `tile_loaded`) or an int handle
//  using -2 = uninit / -1 = failed (`s_editions_tex`, `g_crt_overlay_tex`).
//  Every lazy texture load and every "run this init exactly once" guard goes
//  through here, so one place decides when a load is attempted and what a
//  failure is cached as.
//
//  The attempt is recorded before load() runs, so a failure is not retried
//  every frame — a missing asset stays failed for the session. That is what
//  the old guards did, and what the draw paths want: they skip on a negative
//  handle rather than stalling on a re-decode each frame.
//
//  Host-linkable: no PSP, GE, HAL or STB calls (same pattern as
//  src/swizzle.c #1331, src/quant.c #1326, src/texture_stats.c #1329).
// ============================================================================

// A lazily-loaded texture handle. Zero-initialise it or use LAZY_TEX_INIT;
// `attempted` false means "no load tried yet", so `handle` is not meaningful.
struct LazyTex {
    int handle;     // >= 0 loaded, -1 failed; meaningless before an attempt
    bool attempted; // an attempt has been made (success or failure)
};

#define LAZY_TEX_INIT {-1, false}

// Return the handle for *lt, calling load() at most once. load() returns the
// handle (>= 0) or -1 on failure; the result is cached either way.
int lazy_tex_get(struct LazyTex *lt, int (*load)(void));

// Forget the attempt so the next lazy_tex_get() calls load() again.
void lazy_tex_reset(struct LazyTex *lt);

// Run init() at most once, guarded by *flag (which must start false). For
// multi-texture initialisers that have no single handle to cache.
void lazy_once(bool *flag, void (*init)(void));
