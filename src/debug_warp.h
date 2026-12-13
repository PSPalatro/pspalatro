#pragma once
// debug_warp.h — Configurable debug warp system for testing
// Provides runtime warp-to-stage with customizable game state (money, ante, etc.)
// Active when g_settings.debug_mode is true; compiles out of release builds.

#include "game_types.h"

struct DebugWarpConfig {
    int money;
    int ante;
    int hands;
    int discards;
    int hand_size;
    int joker_slots;
    int shop_items;
};

extern struct DebugWarpConfig g_debug_warp;

// Apply warp config and jump to stage (clean slate via game_restart_game)
void debug_warp_to(enum GameStage stage);

// Set config to sane defaults for a given stage
void debug_warp_defaults(enum GameStage stage);
