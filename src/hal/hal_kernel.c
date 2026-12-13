#include "global.h"
#include "debug_log.h"
#include "hal_kernel.h"
#include <pspkernel.h>
#include <psptypes.h>

// ─── Cache control ─────────────────────────────────────────────────────────
void hal_kernel_dcache_writeback_invalidate_all(void) { sceKernelDcacheWritebackInvalidateAll(); }
void hal_kernel_dcache_writeback_all(void) { sceKernelDcacheWritebackAll(); }
void hal_kernel_dcache_writeback_range(const void *ptr, unsigned int size) { sceKernelDcacheWritebackRange(ptr, size); }

// ─── Process control ───────────────────────────────────────────────────────
// #2679: every exit route flushes the log first. main()'s loop drains on the HOME
// callback, but the Quit menu calls this directly, and sceKernelExitGame never
// returns — without this, a quit is as silent as a crash. debug_log_shutdown() is
// idempotent, so the HOME path (which already shut the log down) is unaffected.
void hal_kernel_exit_game(void) {
    debug_log_shutdown();
    sceKernelExitGame();
}

// ─── Memory info ───────────────────────────────────────────────────────────
uint32_t hal_kernel_total_free_mem_size(void) { return (uint32_t)sceKernelTotalFreeMemSize(); }
uint32_t hal_kernel_max_free_mem_size(void)  { return (uint32_t)sceKernelMaxFreeMemSize();  }

// ─── Thread sleep ──────────────────────────────────────────────────────────
void hal_kernel_delay_thread(uint32_t us) { sceKernelDelayThread(us); }

// ─── Exit callback registration ────────────────────────────────────────────
// ponytail: static shim converts PSP's (int,int,void*) callback signature
// to the simpler void(*)(void) that callers use. The global g_user_exit_cb
// is set once at startup and does not need to be re-entrant.
static hal_kernel_exit_callback_fn g_user_exit_cb = NULL;

static int exit_callback_shim(int arg1, int arg2, void *common) {
    (void)arg1; (void)arg2; (void)common;
    if (g_user_exit_cb) g_user_exit_cb();
    return 0;
}

void hal_kernel_register_exit_callback(hal_kernel_exit_callback_fn fn) {
    g_user_exit_cb = fn;
    SceUID cbid = sceKernelCreateCallback("Exit Callback", exit_callback_shim, NULL);
    sceKernelRegisterExitCallback(cbid);
}

// ─── Thread create/start/sleep ─────────────────────────────────────────────
hal_thread_id hal_kernel_create_thread(const char *name, void (*entry)(void *), int priority, int stack_size) {
    // ponytail: cast needed — PSP's SceKernelThreadEntry takes (SceSize, void*) not (void*).
    // On MIPS the calling convention is compatible (args in registers, caller cleans up).
    return sceKernelCreateThread(name, (SceKernelThreadEntry)entry, priority, stack_size, 0, 0);
}

void hal_kernel_start_thread(hal_thread_id thid) { sceKernelStartThread(thid, 0, 0); }
void hal_kernel_sleep_thread_cb(void) { sceKernelSleepThreadCB(); }
