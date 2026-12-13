#pragma once

// ponytail: CPU/bus/memory clock control. Set to (333, 333, 166) for full
// speed. Add hal_power_get_battery_life() / hal_power_is_low_battery() if
// needed; not required for this commit.
void hal_power_set_clock(int cpu_mhz, int bus_mhz, int mem_mhz);

// ─── Clock readback (#1076) ─────────────────────────────────────────────────
// The game only *sets* the clock (hal_power_set_clock) and never confirms what
// the silicon actually reports. hal_power_get_clock reads back the real
// CPU/bus/mem frequencies (scePowerGet*ClockFrequencyInt) so the bench can
// verify 222 vs 333 MHz on-device.
typedef struct hal_power_clock {
    int cpu_mhz;
    int bus_mhz;
    int mem_mhz;
} hal_power_clock;
hal_power_clock hal_power_get_clock(void);

// ─── Suspend guard (#855) ────────────────────────────────────────────────
// While a save write is in flight the power switch must not interrupt it: a
// suspend mid-rename leaves a half-written save file on the Memory Stick.
// scePowerLock(0) defers a power-button press until scePowerUnlock(0) — the
// kernel fires the pending switch immediately after unlock (pspsdk docs),
// so the write completes before any suspend-state change.
void hal_power_lock_suspend(void);
void hal_power_unlock_suspend(void);

// ─── Power callback registration (#855) ──────────────────────────────────
// PSP delivers power events (PSP_POWER_CB_*) to callbacks registered via
// scePowerRegisterCallback. Same shim pattern as hal_kernel_register_exit_callback.
typedef void (*hal_power_callback_fn)(int unknown, int power_info);
void hal_power_register_suspend_callback(hal_power_callback_fn fn);
