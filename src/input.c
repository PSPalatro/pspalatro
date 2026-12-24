#include "global.h"
#include "input_api.h"
#include "hal/hal_pad.h"
#include "qa_input.h" // qa_input_init/inject call sites (#2251; QA builds only)

PadState g_pad, g_last_pad;

// ─── Hold-to-key-repeat ─────────────────────────────────────────────────
#define REPEAT_DELAY 24  // ticks at 60fps → ~400ms before first repeat
#define REPEAT_RATE   6  // ticks at 60fps → ~100ms between subsequent repeats

static uint32_t g_repeat_timers[16];  // one counter per button bit position

static int button_to_idx(unsigned int button)
{
    return __builtin_ctz(button);  // 0x0001→0, 0x0002→1, 0x0004→2, …
}

// ─── Analog stick ──────────────────────────────────────────────────────────
#define ANALOG_DEADZONE  48   // ~37% of full range [-128, 127]

// Analog direction encoding: 0=none, 1=UP, 2=DOWN, 3=LEFT, 4=RIGHT
// Returns cardinal direction, prioritizing axis with larger deflection.
// PSP analog (after hal_pad centering): -128 = left/up, 0 = center, 127 = right/down
static int analog_read_dir(int8_t lx, int8_t ly)
{
    int ax = abs(lx);
    int ay = abs(ly);

    if (ax > ay) {
        if (lx < -ANALOG_DEADZONE) return 3; // LEFT
        if (lx >  ANALOG_DEADZONE) return 4; // RIGHT
    } else {
        if (ly < -ANALOG_DEADZONE) return 1; // UP
        if (ly >  ANALOG_DEADZONE) return 2; // DOWN
    }
    return 0;
}

static uint32_t analog_dir_to_button(int dir)
{
    switch (dir) {
        case 1: return PSP_CTRL_UP;
        case 2: return PSP_CTRL_DOWN;
        case 3: return PSP_CTRL_LEFT;
        case 4: return PSP_CTRL_RIGHT;
        default: return 0;
    }
}

// ─── QA scripted-input driver (PSP-288) ───────────────────────────────────
// Lives in input/qa_driver.c (#2251) — same #ifdef contract, file boundary
// instead of a mid-file block. This TU keeps only the two call sites:
// qa_input_init() in input_init() and qa_input_inject() in input_update().

// ─── Init ─────────────────────────────────────────────────────────────────
void input_init(void) {
    hal_pad_init();
    memset(g_repeat_timers, 0, sizeof(g_repeat_timers));
#ifdef PSP_LATRO_QA_INPUT
    qa_input_init();
#endif
}

// ─── Per-frame update ─────────────────────────────────────────────────────
// Injects analog stick as directional buttons so the existing repeat
// infrastructure (input_was_button_repeated) handles auto-repeat for free.
// Injection happens BEFORE the repeat-timer loop so timers track analog holds.
void input_update(void) {
    memcpy(&g_last_pad, &g_pad, sizeof(PadState));
    hal_pad_read(&g_pad);

#ifdef PSP_LATRO_QA_INPUT
    // ── QA script injection (PSP-288) ──
    // Same seam as the analog injection below: g_last_pad was snapshotted
    // BEFORE this, so a synthetic press registers as a fresh edge and hold
    // repeats advance through the normal timer loop.
    qa_input_inject();
#endif

    // ── Analog stick → directional button injection ──
    int adir = analog_read_dir(g_pad.Lx, g_pad.Ly);
    if (adir)
        g_pad.Buttons |= analog_dir_to_button(adir);

    // Advance or reset repeat timers per button
    for (int i = 0; i < 16; i++) {
        uint32_t bit = 1u << i;
        if (g_pad.Buttons & bit) {
            if (g_repeat_timers[i] < UINT32_MAX)
                g_repeat_timers[i]++;
        } else {
            g_repeat_timers[i] = 0;
        }
    }
}

// ─── Button query functions ───────────────────────────────────────────────

bool input_is_button_down(unsigned int button)
{
    return g_pad.Buttons & button;
}

// #2554: a press swallowed by a lock is replayed for exactly one frame. The
// mask is the queued edge, not the held state, so a button released during the
// lock still fires on release (rewinding g_last_pad alone would lose it).
static unsigned int g_replay_press = 0;

unsigned int input_pressed_edges(void) {
    return g_pad.Buttons & ~g_last_pad.Buttons;
}

void input_replay_press(unsigned int mask) {
    g_replay_press |= mask;
}

void input_clear_replay(void) {
    g_replay_press = 0;
}

bool input_was_button_pressed(unsigned int button)
{
    return ((!(g_last_pad.Buttons & button) && (g_pad.Buttons & button)) || (g_replay_press & button)) ? true : false;
}

bool input_was_button_released(unsigned int button)
{
    // #2938: a press queued during a panel lock is replayed on unlock. If the
    // button is already up by then, the physical press+release happened inside
    // the lock: report the release too so release-gated actions (hand card
    // selection, play/discard/cancel) fire once on the unlock frame.
    if ((g_replay_press & button) && !(g_pad.Buttons & button))
        return true;
    return (g_last_pad.Buttons & button) && !(g_pad.Buttons & button);
}

bool input_was_button_repeated(unsigned int button)
{
    // Edge press — fire immediately (same as input_was_button_pressed)
    if (!(g_last_pad.Buttons & button) && (g_pad.Buttons & button))
        return true;

    // Not held — no repeat
    if (!(g_pad.Buttons & button))
        return false;

    // Held long enough? Fire every REPEAT_RATE ticks after initial REPEAT_DELAY
    int idx = button_to_idx(button);
    uint32_t t = g_repeat_timers[idx];
    return t >= REPEAT_DELAY && (t - REPEAT_DELAY) % REPEAT_RATE == 0;
}

void input_consume_button(unsigned int button)
{
    // Prevent edge detection: make the button appear already-pressed last frame
    // and clear the current press so input_was_button_pressed returns false.
    g_last_pad.Buttons |= button;
    g_pad.Buttons &= ~button;
}
