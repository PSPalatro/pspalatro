#pragma once

#include <stdint.h>

// ─── Cache control ─────────────────────────────────────────────────────────
void hal_kernel_dcache_writeback_invalidate_all(void);
void hal_kernel_dcache_writeback_all(void);
void hal_kernel_dcache_writeback_range(const void *ptr, unsigned int size);

// ─── Process control ───────────────────────────────────────────────────────
void hal_kernel_exit_game(void);

// ─── Memory info (returns bytes; caller divides by 1024 for KB) ────────────
uint32_t hal_kernel_total_free_mem_size(void);
uint32_t hal_kernel_max_free_mem_size(void);

// ─── Thread sleep ──────────────────────────────────────────────────────────
void hal_kernel_delay_thread(uint32_t us);

// ─── Exit callback registration ────────────────────────────────────────────
// ponytail: simple wrapper for the common case. The full PSP callback API
// has 3 args (name, fn, arg); the typical "exit callback" needs only the
// function pointer. Callers can use hal_kernel_register_exit_callback(fn)
// which handles the boilerplate (name string, NULL arg).
typedef void (*hal_kernel_exit_callback_fn)(void);
void hal_kernel_register_exit_callback(hal_kernel_exit_callback_fn fn);

// ─── Thread create/start/sleep (for callbacks.c) ───────────────────────────
// ponytail: these 3 wrappers cover the call sites in callbacks.c. The
// full PSP API takes more args (priority, stack size, attributes); we
// hardcode the values used in callbacks.c.
typedef int32_t hal_thread_id;
hal_thread_id hal_kernel_create_thread(const char *name, void (*entry)(void *), int priority, int stack_size);
void hal_kernel_start_thread(hal_thread_id thid);
void hal_kernel_sleep_thread_cb(void);
