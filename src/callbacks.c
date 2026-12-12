#include "global.h"
#include "debug_log.h"
#include "hal/hal_kernel.h"
#include "hal/hal_power.h"
#include <psppower.h>

static int exitRequest = 0;

int running(void) {
    return !exitRequest;
}

void exitCallback(void)
{
	exitRequest = 1;
}

// #855 (Half A): suspend during save I/O is deferred, not blocked here — the
// deferral is the power-switch lock the save guard holds (scePowerLock, see
// save.c save_guard_begin/end). The kernel queues the power-button press and
// fires it after unlock, so no suspend-state change happens mid-write. This
// callback observes the event and logs the deferral; Half B (#1066) hooks
// the save-on-suspend here: the callback runs on the PSP callback thread
// while the main loop may be mid-frame, so it only ARMS the request and
// holds one extra power lock — the actual checkpoint runs on the main
// thread in save_pending_suspend_drain(), which then releases the lock so
// the deferred power-off fires.
static volatile int g_suspend_save_pending = 0;

static void suspendCallback(int unknown, int power_info)
{
	(void)unknown;
	// #1077: log every callback fire with the raw power bits so the bench can
	// confirm PSP_POWER_CB_POWER_SWITCH (+ resume bits) on real hardware.
	debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "suspend_cb",
		"power_info_i", power_info, NULL);
	if ((power_info & PSP_POWER_CB_POWER_SWITCH) && save_suspend_blocked())
		debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "suspend_deferred", "reason", "save io in flight", NULL);
	// #1066: arm the main-thread checkpoint save. The extra power lock keeps
	// the kernel from powering off until the save lands. Skipped while a
	// write is already in flight (#855 guard held): that write already holds
	// the lock, completes atomically, and its unlock fires the deferred
	// power-off — a second writer would race it.
	if ((power_info & PSP_POWER_CB_POWER_SWITCH) && !save_suspend_blocked() && !g_suspend_save_pending) {
		g_suspend_save_pending = 1;
		hal_power_lock_suspend();
	}
}

// Called from the main loop every frame (game_run_frame). Drains the suspend
// save request armed by suspendCallback: runs the checkpoint (best-effort —
// it self-gates on coroutine/guard/run-active) and releases the extra power
// lock so the deferred power-off fires. The lock is released even when the
// checkpoint skips — the power button must never stay locked.
void save_pending_suspend_drain(void)
{
	if (!g_suspend_save_pending)
		return;
	g_suspend_save_pending = 0;
	game_save_checkpoint();
	hal_power_unlock_suspend();
}

int callbackThread(SceSize args, void *argp)
{
	hal_kernel_register_exit_callback(exitCallback);
	hal_kernel_sleep_thread_cb();
	return 0;
}

void setup_callbacks(void)
{
	// ponytail: cast needed because PSP's SceKernelThreadEntry takes (SceSize, void*) not (void*).
	hal_thread_id thid = hal_kernel_create_thread("update_thread", (void(*)(void*))callbackThread, 0x11, 0xFA0);
	if (thid >= 0)
	{
		hal_kernel_start_thread(thid);
	}
	// Power callback registers directly (no thread needed); the save guard
	// lock defers the actual suspend while a write is in flight (#855).
	hal_power_register_suspend_callback(suspendCallback);
}
