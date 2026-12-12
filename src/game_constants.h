#pragma once

// ═════════════════════════════════════════════════════════════════════════════
//  game_constants.h — Named constants for array bounds and magic numbers
// ═════════════════════════════════════════════════════════════════════════════
// Keep this file lean.  Only add constants that replace raw numeric literals
// scattered across the codebase.  Constants already #define'd in game_types.h,
// global.h, types.h, or dedicated API headers belong there, not here.

// Focus list — max focusable UI nodes (was hardcoded 64)
#define MAX_FOCUS_BUTTONS  64

// Test runner — max recorded test results (was hardcoded 16)
#define MAX_TEST_RESULTS   16

// Max cards displayed in scoring / game played-cards row (was hardcoded 5/8)
#define MAX_SCORED_CARDS    5
