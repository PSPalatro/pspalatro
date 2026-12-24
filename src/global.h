#pragma once

// ═════════════════════════════════════════════════════════════════════════════
//  global.h — Master include header for PSPalatro
//  ═════════════════════════════════════════════════════════════════════════════
//  This file is a convenience include that pulls in all focused API headers.
//  Each API has its own dedicated header below.
//
//  Organization:
//    types.h        — Foundation: includes, macros, colors, basic structs
//    game_types.h   — Game data model: Joker, GameState, SaveData, etc.
//    game_util_api.h — Game utility functions
//    events_api.h   — Automated event queue and animation events
//    game_api.h     — Core game logic and state management
//    draw_api.h     — Layout constants, draw init, particles
//    graphics_api.h — Texture loading, fonts, quad drawing
//    audio_api.h    — Music playback and sound effects
//    input_api.h    — PSP button input handling
//    archive_api.h  — .love archive file loading
//    ini_api.h      — Configuration file parsing
//    ui.h           — UI container system, widgets, trees
// ═════════════════════════════════════════════════════════════════════════════

#include "types.h"
#include "project_info.h"
#include "ease.h"
#include "anim_track.h"
#include "game_constants.h"
#include "game_types.h"
#include "game_util_api.h"
#include "events_api.h"
#include "events_score_stages.h"
#include "juice_math.h"
#include "shake_math.h"
#include "move_math.h"
#include "hand_layout.h"
#include "card_motion.h"
#include "hover_feedback.h"
#include "game_api.h"
#include "debug_state_dump.h"
#include "dbg_mem.h"
#include "draw_api.h"
#include "audio_api.h"
#include "graphics_api.h"
#include "input_api.h"
#include "archive_api.h"
#include "ini_api.h"
#include "lazy_tex.h"
#include "colors.h"
#include "ui.h"
#include "ui/panel.h" // the panel's regions and the shop overlay's rows (#2551, #2499)
#include "externs.h"
#include "debug_warp.h"
