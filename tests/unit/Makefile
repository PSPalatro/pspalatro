

CC = gcc

# Avoid passing GNU ld-only flags on macOS (Darwin)
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Darwin)
# #2327: AddressSanitizer cannot start on macOS. Apple clang's runtime aborts
# before main() with
#   AddressSanitizer: CHECK failed: sanitizer_malloc_mac.inc:189
#   "((!asan_init_is_running)) != (0)"
# on the arm64 macOS 15+/26 toolchains (clang-1500.3.9.4, Darwin 25.5.0). It is
# reproducible with a three-line malloc/strcpy program, so it is the toolchain,
# not these flags — do not "fix" it by chasing a CFLAG. LeakSanitizer is also
# unavailable on Darwin by design. Neither can substitute for CI's Linux lane,
# which still runs address,undefined exactly as before.
#
# UBSan has no such dependency and was measured working here, so it stays on: a
# local `make test` now catches out-of-bounds and integer UB that a
# sanitizer-less build hid. The finding scan in `run` is platform-agnostic and
# matches the same ubsan-waivers.txt, so Darwin and Linux agree on what is
# tolerated. check-sanitizer-lane proves both lanes still catch (see below).
CFLAGS = -Wall -Wextra -I../../src -I../../build/host-gen -I../../build -DHOST_TEST -DDBG_MEM_DISABLE -g -ffunction-sections -fdata-sections -fsanitize=undefined
LDFLAGS = -Wl,-dead_strip -fsanitize=undefined
else
CFLAGS = -Wall -Wextra -I../../src -I../../build/host-gen -I../../build -DHOST_TEST -DDBG_MEM_DISABLE -g -ffunction-sections -fdata-sections -fsanitize=address,undefined
LDFLAGS = -Wl,--gc-sections -fsanitize=address,undefined -lm
endif

# Version: match root Makefile (derives from git history) — ui_menu.c displays VERSION_SHORT
VERSION_BASE   := $(shell git -C ../.. rev-list --count HEAD 2>/dev/null || echo "0")
VERSION_TAG    := v$(VERSION_BASE)
VERSION_HASH   := $(shell cd ../.. && git rev-parse --short HEAD 2>/dev/null || echo "unknown")
GIT_VERSION    = $(VERSION_TAG)_$(VERSION_HASH)
VERSION_SHORT  = $(VERSION_TAG)
CFLAGS += -DGIT_VERSION=\"$(GIT_VERSION)\" -DVERSION_SHORT=\"$(VERSION_SHORT)\"

# #2623: host-test generated declarations live in their own directory, NOT
# build/generated. The root Makefile's full-bake target is
# $(TEX_GEN_DIR)/tex_manifest.c; a headers-only file written there would look up
# to date to the EBOOT build and be linked with most textures missing. See the
# generator rules below.
HOST_GEN = ../../build/host-gen/generated

EX_SRCS = test_example.c
EX_TARGET = test_example


GU_SRCS = test_game_util.c ../../src/game_util.c test_stubs.c ../../src/game_data.c
GU_TARGET = test_game_util

IN_SRCS = test_ini.c ../../src/ini.c test_stubs.c
IN_TARGET = test_ini

# #2047: the two capacity rules. game_util_has_room_in_jokers() subtracts
# negative_count — a negative joker does not consume a slot — and that
# subtraction is invisible from outside: no frame shows it and there is no
# golden for the joker row's fullness. Neither function name appears in any test
# source, but 34 suites link the real game_util.c, so absence by name proves
# nothing; a probe print in each, run across the whole host suite, recorded ZERO
# calls (with a direct-call control that fired both). Same link set as GU, since
# both rules are pure reads of game state. The nearby util_shop twins
# (game_util_is_joker_slot_available et al) are NOT linked: this suite is about
# the two functions the issue names, and test_game_shop.c already covers the
# twins' behaviour.
CAP_SRCS = test_capacity_rules.c ../../src/game_util.c test_stubs.c ../../src/game_data.c
CAP_TARGET = test_capacity_rules

# #2054: the invariant CAP_SRCS cannot pin, because the violation is unreachable
# from every current writer. Links the REAL game_add_joker/game_remove_joker so
# the add and remove paths are exercised rather than restated.
JNEG_SRCS = test_joker_negative_invariant.c ../../src/game_items.c ../../src/game_util.c test_stubs.c ../../src/game_data.c
JNEG_TARGET = test_joker_negative_invariant

LAY_SRCS = test_layout.c ../../src/game_util.c test_stubs.c ../../src/game_data.c
LAY_TARGET = test_layout

TREE_SRCS = test_ui_tree.c ../../src/ui/ui.c ../../src/ui/ui_def.c ../../src/ui/ui_menu.c ../../src/screen/menu.c ../../src/screen/credits.c ../../src/game_data.c test_stubs.c
TREE_TARGET = test_ui_tree

# #1636: the text-fit rule (ui_measure_text_node) and the audit built on it
# (ui_text_fit_collect), driven by the SHIPPING font metrics read from
# assets/runtime/fonts/*.fnt. Same link set as TREE so the audit can run over a real
# screen tree (the UI_SCREEN_MENU slot root) and not only over a tree this test built.
TFIT_SRCS = test_text_fit.c ../../src/ui/ui.c ../../src/ui/ui_def.c ../../src/ui/ui_menu.c ../../src/screen/menu.c ../../src/screen/credits.c ../../src/game_data.c test_stubs.c
TFIT_TARGET = test_text_fit

SL_SRCS = ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_poker_eval.c ../../src/game_shop.c ../../src/game_state.c ../../src/game_util.c ../../src/ini.c ../../src/save.c ../../src/save_run.c ../../src/save_highscores.c ../../src/save_collection.c ../../src/save_settings.c ../../src/save_profile.c ../../src/ui/ui.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/anim_track.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_save_load.c test_stubs.c ../../src/hand_layout.c
SL_TARGET = test_save_load
# #2961: diagnostic/capture builds must not persist fabricated state. Built
# with -DMEM_MEASURE so SAVE_WRITES_DISABLED is active, then every save entry
# point is called with the MEM_MEASURE all-discovered collection in memory.
SDG_SRCS = ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_poker_eval.c ../../src/game_shop.c ../../src/game_state.c ../../src/game_util.c ../../src/ini.c ../../src/save.c ../../src/save_run.c ../../src/save_highscores.c ../../src/save_collection.c ../../src/save_settings.c ../../src/save_profile.c ../../src/ui/ui.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/anim_track.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_diagnostic_save_disable.c test_stubs.c ../../src/hand_layout.c
SDG_TARGET = test_diagnostic_save_disable
$(SDG_TARGET): CFLAGS += -DMEM_MEASURE
ST_SRCS = ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_poker_eval.c ../../src/game_shop.c ../../src/game_state.c ../../src/game_util.c ../../src/ini.c ../../src/save.c ../../src/save_run.c ../../src/save_highscores.c ../../src/save_collection.c ../../src/save_settings.c ../../src/save_profile.c ../../src/ui/ui.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/anim_track.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_stats.c test_stubs.c ../../src/hand_layout.c
ST_TARGET = test_stats

CLU_SRCS = ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_poker_eval.c ../../src/game_shop.c ../../src/game_state.c ../../src/game_util.c ../../src/ini.c ../../src/save.c ../../src/save_run.c ../../src/save_highscores.c ../../src/save_collection.c ../../src/save_settings.c ../../src/save_profile.c ../../src/ui/ui.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/anim_track.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_collection_unlock.c test_stubs.c ../../src/hand_layout.c
CLU_TARGET = test_collection_unlock
SC_SRCS = ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_poker_eval.c ../../src/game_shop.c ../../src/game_state.c ../../src/game_util.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/anim_track.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_scoring.c test_stubs.c ../../src/hand_layout.c
SC_TARGET = test_scoring

EVENTS_CHILDREN = ../../src/joker_effect_table.c ../../src/joker_predicates.c ../../src/events_joker_table.c ../../src/joker_independent.c ../../src/events_score.c ../../src/events_actions_generic.c ../../src/events_actions_spectral.c ../../src/events_actions_tarot.c ../../src/events_actions_shop_buy.c ../../src/events_actions.c ../../src/events_actions_blind_booster.c
# game.c + game_poker_eval.c (#985): the Hanged Man coroutine test drives the
# REAL game_discard_card / game_remove_card_from_full_deck / game_add_card_to_full_deck
# (weak-stubbed in test_stubs.c); game.c pulls in game_get_selected_poker_hand.
AE_SRCS = test_automated_events.c ../../src/automated_events.c ../../src/anim_track.c ../../src/game_util.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c test_stubs.c ../../src/game_data.c ../../src/game_items.c ../../src/util_shop.c ../../src/util_boss.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c ../../src/save_profile.c ../../src/game.c ../../src/game_poker_eval.c $(EVENTS_CHILDREN) ../../src/hand_layout.c
AE_TARGET = test_automated_events

# #2475: the sequence clock. Drives the REAL scoring coroutine (events_score.c)
# through its setup boundaries while stepping the REAL movement spring, and
# asserts each boundary opened only once its row had parked. Needs game.c
# (played-hand/scored-row placement) and game_state.c (g_settings + the hand
# tables) — the ES target's weak stubs stand in for both, which is why the
# motion never happens there and this is a separate suite.
CCK_SRCS = test_card_clock.c ../../src/automated_events.c ../../src/anim_track.c ../../src/game_util.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c test_stubs.c ../../src/game_data.c ../../src/game_items.c ../../src/util_shop.c ../../src/util_boss.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c ../../src/save.c ../../src/save_run.c ../../src/save_highscores.c ../../src/save_collection.c ../../src/save_settings.c ../../src/save_profile.c ../../src/game.c ../../src/game_poker_eval.c ../../src/game_state.c ../../src/ui/ui.c ../../src/ui/ui_scoring.c ../../src/ui/ui_def.c $(EVENTS_CHILDREN) ../../src/hand_layout.c
CCK_TARGET = test_card_clock

INM_SRCS = test_input_menu.c ../../src/input/input_menu.c ../../src/ui/ui.c ../../src/ui/ui_def.c ../../src/ui/ui_menu.c ../../src/screen/menu.c ../../src/screen/credits.c ../../src/game_data.c ../../src/game_util.c ../../src/input_nav.c test_stubs.c
INM_TARGET = test_input_menu

# MNC (#1477): the main menu's nav graph as a player drives it. INM pins the
# *destination* of an already-focused PLAY; nothing pinned what boot focuses, or
# that reaching it is not a walk through EXIT. That graph changed and the docs
# that described it ended up instructing a player toward the quit button.
MNC_SRCS = test_menu_nav_chain.c ../../src/input/input_menu.c ../../src/ui/ui.c ../../src/ui/ui_def.c ../../src/ui/ui_menu.c ../../src/screen/menu.c ../../src/screen/credits.c ../../src/game_data.c ../../src/game_util.c ../../src/input_nav.c test_stubs.c
MNC_TARGET = test_menu_nav_chain

IMX_SRCS = test_input_matrix.c ../../src/game_input.c ../../src/input/input_game.c ../../src/input/input_pause.c ../../src/input/input_shop.c ../../src/input/input_menu.c ../../src/input_nav.c test_stubs.c
IMX_TARGET = test_input_matrix
# input_game.c / input_shop.c reference the *avail predicates and VISIBLE_HAND_ROWS
# that the unity build supplies via include order (util_shop.c, screen/runinfo.c) —
# the preamble declares the predicates, -D supplies the macro.
$(IMX_TARGET): CFLAGS += -DVISIBLE_HAND_ROWS=10 -include test_input_matrix_preamble.h

GS_SRCS = ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_poker_eval.c ../../src/game_shop.c ../../src/game_state.c ../../src/game_util.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/ui/ui.c ../../src/ui/ui_scoring.c ../../src/ui/ui_def.c ../../src/anim_track.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_game_state.c test_stubs.c ../../src/hand_layout.c
GS_TARGET = test_game_state
# #2248: debug_warp_to() routes through game_go_to_stage() — same closure as
# the GS suite (game_state.c and friends) plus debug_warp.c and the menu
# tree builder the MENU warp rebuilds. Definitions live here (before the
# targets.mk include); the build rule sits with the other rules below.
DWARP_SRCS = test_debug_warp.c ../../src/debug_warp.c ../../src/ui/ui_menu.c ../../src/screen/menu.c ../../src/screen/credits.c ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_poker_eval.c ../../src/game_shop.c ../../src/game_state.c ../../src/game_util.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/ui/ui.c ../../src/ui/ui_scoring.c ../../src/ui/ui_def.c ../../src/anim_track.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c ../../src/hand_layout.c
DWARP_TARGET = test_debug_warp

SP_SRCS = test_seal_pipeline.c ../../src/game_state.c ../../src/game_util.c ../../src/tag.c ../../src/tag_data.c ../../src/anim_track.c test_stubs.c ../../src/game_data.c
SP_TARGET = test_seal_pipeline
# #1831: shop focus-zone regression. Links the REAL game_go_to_stage — the
# booster/blind-select targets stub it out, and the bug lived in that function.
SFZ_SRCS = test_shop_focus_zone.c ../../src/game_state.c ../../src/game_util.c ../../src/game_data.c \
           ../../src/util_shop.c ../../src/tag.c ../../src/tag_data.c ../../src/anim_track.c test_stubs.c
SFZ_TARGET = test_shop_focus_zone

# #2034: the booster opening beat's state machine. Links NO src/*.c on purpose —
# the beat is pure functions over a tick in a header, and the renderers that
# consume it (screen/booster.c, draw_gameplay.c) cannot be linked here because
# they pull in the UI tree. That is the reason the arithmetic lives in a header:
# so the test and the renderers execute the same code. Depends on the header
# explicitly, so a beat change rebuilds it.
BOST_SRCS = test_booster_open_beat.c
BOST_TARGET = test_booster_open_beat

VOUCHER_SRCS = ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_poker_eval.c ../../src/game_shop.c ../../src/game_state.c ../../src/game_util.c ../../src/util_shop.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/anim_track.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c test_voucher_pipeline.c ../../src/hand_layout.c
VOUCHER_TARGET = test_voucher_pipeline

BE_SRCS = test_boss_effects.c ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_util.c ../../src/game_poker_eval.c ../../src/game_state.c ../../src/util_boss.c ../../src/challenge.c test_stubs.c ../../src/hand_layout.c
# #2111: a boss debuff holding a raw joker slot must not outlive a sale.
# Links the real game_remove_joker()/game_clear_boss_effects() so the
# re-indexing is exercised rather than restated.
BE2111_SRCS = test_boss_effects_2111.c ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_util.c ../../src/game_poker_eval.c ../../src/game_state.c ../../src/util_boss.c ../../src/challenge.c test_stubs.c ../../src/hand_layout.c
BE2111_TARGET = test_boss_effects_2111
BE_TARGET = test_boss_effects


BL_SRCS = test_blind_select.c ../../src/ui/ui.c ../../src/ui/ui_def.c ../../src/tag.c ../../src/tag_data.c test_stubs.c
BL_TARGET = test_blind_select

# BLB (#2032): the REAL blind-select builder. BL_SRCS above never links
# ../../src/screen/blinds.c, so the 874-line file that actually assembles the
# tree — including the ui_set_id() contract input routing depends on — had no
# host coverage, and test_blind_select.c's five cases assert nothing (they call
# a stubbed ui_blind_select_draw()). A file with the right NAME is not coverage.
#
# This target links blinds.c for real. The two HOST_TEST-excluded pieces it
# needs (ui_tween_to/ui_tween_snap and the file-scoped sidebar helpers) are
# weak-stubbed at the top of the test, per the test_stubs.c pattern above —
# linking ui_builders.c supplies ui_sort_layer_walk, which #1813 deliberately
# left outside the HOST_TEST guard.
BLB_SRCS = test_blinds_builder.c ../../src/screen/blinds.c ../../src/ui/ui.c \
           ../../src/ui/ui_def.c ../../src/ui/ui_builders.c ../../src/ui/sidebar.c \
           ../../src/tag.c ../../src/tag_data.c ../../src/game_util.c \
           ../../src/game_data.c ../../src/anim_track.c ../../src/juice_math.c ../../src/util_boss.c \
           ../../src/ui/panel.c test_stubs.c
BLB_TARGET = test_blinds_builder

# BLD (#2109): the real blind-select DRAW path. BLB above covers the builder
# properly, but it weak-stubs game_draw_blind_select() (test_blinds_builder.c:70),
# so the screen's most behaviour-carrying half had no host coverage: the frame
# clock, the boss glow gate, the baked panel overlays and the ui_draw() call.
# #2109's mutation proof -- make the screen draw nothing, the suite stays green
# -- holds for every one of those lines.
#
# The graphics_* calls are recorded rather than linked: draw_core.c needs the
# PSP GPU, and what this screen is judged on is the draw LIST, not the pixels.
BLD_SRCS = test_blinds_draw.c ../../src/screen/blinds.c ../../src/ui/ui.c \
           ../../src/ui/ui_def.c ../../src/ui/ui_builders.c ../../src/ui/sidebar.c \
           ../../src/tag.c ../../src/tag_data.c ../../src/game_util.c ../../src/util_boss.c \
           ../../src/game_data.c ../../src/anim_track.c ../../src/ui/panel.c test_stubs.c
BLD_TARGET = test_blinds_draw

# game_items.c defines game_tick_perishable_jokers (line 342) +
# game_charge_rental_fees (line 364), which automated_events' unity-included
# events_score.c / events_actions.c call (sticker mechanics, #822). Without it
# test_events_score failed to link on every build.
# game_state.c + game_poker_eval.c: golden scripted-hand tests (#955) drive the
# REAL scoring chain — game_init_logic() base tables (game_state.c) + real hand
# detection (game_poker_eval.c) + real scoring coroutine (events_score.c via
# the unity build). The game.c functions those pull in are weak-stubbed in
# test_events_score.c.
ES_SRCS = test_events_score.c ../../src/automated_events.c ../../src/anim_track.c ../../src/game_util.c ../../src/game_data.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c test_stubs.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c ../../src/game_items.c ../../src/save.c ../../src/save_run.c ../../src/save_highscores.c ../../src/save_collection.c ../../src/save_settings.c ../../src/save_profile.c ../../src/game_state.c ../../src/game_poker_eval.c ../../src/util_boss.c $(EVENTS_CHILDREN)
ES_TARGET = test_events_score

JP_SRCS = test_joker_predicates.c test_stubs.c ../../src/game_data.c ../../src/game_util.c
JP_TARGET = test_joker_predicates

# #2138: the four table-driven predicate defects. Unlike test_joker_predicates.c
# — which asserts against local structs and never calls the predicate — this
# calls joker_eval_predicate() and reads g_joker_effects[], so it needs the real
# joker_predicates.c / joker_effect_table.c / events_joker_table.c rather than
# stubs. Hence the events children, same as ES_SRCS. automated_events.c is
# required too — joker_predicates.c reads g_automated_event (JP_GLOBAL_HANDS_EQ_0
# and friends), so the link fails without it.
JP2138_SRCS = test_joker_parity_2138.c test_stubs.c ../../src/automated_events.c ../../src/game_util.c ../../src/game_data.c ../../src/anim_track.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/game_items.c ../../src/util_shop.c ../../src/util_boss.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c ../../src/save_profile.c ../../src/game.c ../../src/game_poker_eval.c $(EVENTS_CHILDREN) ../../src/hand_layout.c
JP2138_TARGET = test_joker_parity_2138

# #2308: the rank-family branches #2138 did not reach. Same shape as JP2138 — calls
# the real joker_eval_predicate() against real JokerEffect/Card values and reads the
# shipped g_joker_effects[] rows, so it needs the real joker_predicates.c /
# joker_effect_table.c / events_joker_table.c rather than stubs, i.e. the events
# children and automated_events.c (joker_predicates.c reads g_automated_event).
JP2308_SRCS = test_joker_parity_2308.c test_stubs.c ../../src/automated_events.c ../../src/game_util.c ../../src/game_data.c ../../src/anim_track.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/game_items.c ../../src/util_shop.c ../../src/util_boss.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c ../../src/save_profile.c ../../src/game.c ../../src/game_poker_eval.c $(EVENTS_CHILDREN) ../../src/hand_layout.c
JP2308_TARGET = test_joker_parity_2308

# #857: joker effect table + independent dispatch — the automated_events unity
# TU (includes joker_effect_table.c / joker_predicates.c / events_joker_table.c /
# joker_independent.c / events_score.c / events_actions*.c) + game_util.c
# (unity-includes util_joker.c) + game_items.c (real game_remove_joker for the
# END_HAND destroy path). The events files were split out of automated_events.c
# in #957 (32e884a), so they link as separate TUs via $(EVENTS_CHILDREN) — same
# unity TU + link set as AE_TARGET (game.c pulls in game_get_selected_poker_hand).
JE_SRCS = test_joker_effects.c ../../src/automated_events.c ../../src/anim_track.c ../../src/game_util.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c test_stubs.c ../../src/game_data.c ../../src/game_items.c ../../src/util_shop.c ../../src/util_boss.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c ../../src/save_profile.c ../../src/game.c ../../src/game_poker_eval.c $(EVENTS_CHILDREN) ../../src/hand_layout.c
JE_TARGET = test_joker_effects

# #2926: card-effect audit pilot suite — same real-handler link set as JE_TARGET,
# using the shared card_effect_fixtures.h test-side helper.
CAE_SRCS = test_card_effect_audit.c $(filter-out test_joker_effects.c,$(JE_SRCS))
CAE_TARGET = test_card_effect_audit

# #857: event action handlers (tarot / spectral / shop_buy / events_actions.c)
# — same unity TU + source set as JE_TARGET; game_items.c provides the REAL
# game_add_joker / game_remove_joker / game_init_* for buy/sell/spectral flows.
EACT_SRCS = test_events_actions.c ../../src/automated_events.c ../../src/anim_track.c ../../src/game_util.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c test_stubs.c ../../src/game_data.c ../../src/game_items.c ../../src/util_shop.c ../../src/util_boss.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c ../../src/save_profile.c ../../src/game.c ../../src/game_poker_eval.c $(EVENTS_CHILDREN) ../../src/hand_layout.c
EACT_TARGET = test_events_actions

UILAYOUT_SRCS = test_ui_layout.c ../../src/ui/ui.c test_stubs.c
UILAYOUT_TARGET = test_ui_layout

GSHOP_SRCS = test_game_shop.c ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_poker_eval.c ../../src/game_shop.c ../../src/game_state.c ../../src/game_util.c ../../src/util_shop.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/anim_track.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c ../../src/hand_layout.c
GSHOP_TARGET = test_game_shop

# #822: sticker mechanics (eternal/perishable/rental) — game_items.c helpers
# + debuff gating (util_boss.c), same link set as test_game_shop
STK_SRCS = test_stickers.c ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_poker_eval.c ../../src/game_shop.c ../../src/game_state.c ../../src/game_util.c ../../src/util_shop.c ../../src/util_boss.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/anim_track.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c ../../src/hand_layout.c
STK_TARGET = test_stickers

TM_SRCS = test_texture_mapping.c ../../src/draw_core.c ../../src/lazy_tex.c test_stubs.c ../../src/game_data.c
TM_TARGET = test_texture_mapping

CH_SRCS = test_challenges.c ../../src/challenge.c test_stubs.c
CH_TARGET = test_challenges
TAG_SRCS = test_tag_system.c ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_util.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c test_stubs.c ../../src/anim_track.c ../../src/game_poker_eval.c ../../src/util_shop.c ../../src/util_boss.c ../../src/hand_layout.c
TAG_TARGET = test_tag_system
# #2964: tag tooltip popup — real draw_hints.c over tag metadata; graphics calls
# are recorded by the suite instead of rasterised.
TAGHINT_SRCS = test_tag_hint.c ../../src/draw_hints.c ../../src/tag_data.c test_stubs.c
TAGHINT_TARGET = test_tag_hint
# The consumable handlers live in events_actions.c / events_actions_tarot.c /
# events_actions_spectral.c, reached through automated_events.c's dispatch
# table. The previous link set (game_data/game_items/game_util/tag/challenge/
# anim_track/game_poker_eval) contained NO event handler at all, which is why
# the 2,814-line suite had to reimplement the effects rather than call them:
# with this handler absent, automated_event_use_planet could not be linked.
# Reusing EACT_SRCS — the same set test_events_actions drives — is what makes
# the assertions in this file describe shipping code.
CE_SRCS = test_consumable_effects.c $(filter-out test_events_actions.c,$(EACT_SRCS))
CE_TARGET = test_consumable_effects

HS_SRCS = test_high_scores.c ../../src/ui/ui_high_scores.c ../../src/ui/ui_common.c ../../src/ui/ui.c ../../src/ui/ui_def.c ../../src/game_data.c test_stubs.c
HS_TARGET = test_high_scores

# #1066: game_settings_load.c calls save_recover_backup (settings.ini is
# committed through the same .bak dance) — save.c must link for the recovery
# path; the dead-stripped sections keep the rest of save.c out of the binary.
SETTINGS_SRCS = test_settings_load.c ../../src/game_settings_load.c ../../src/ini.c ../../src/save.c test_stubs.c
SETTINGS_TARGET = test_settings_load

COL_SRCS = test_colors.c
COL_TARGET = test_colors

# #1005: sidebar_bg carray must reproduce the source PNG in the draw region
# UV(0,0,126,272) — 0x0000 (transparent black) in that region = black render.
SB_SRCS = test_sidebar_bake.c
SB_TARGET = test_sidebar_bake

# #1285: sidebar build + update data wiring — tree structure + text values
# #1591: sidebar.c now owns the shared money count-up, so this target needs the
# animation pool the tween is built on (the test counts active tracks).
# #1548: the blind chip's juice is the §5.1 curve, so this target needs juice_math.c
# (pure functions, no other dependency); the warning's entry counter is stubbed in
# test_sidebar.c, which does not link util_boss.c.
SBD_SRCS = test_sidebar.c ../../src/ui/sidebar.c ../../src/ui/ui.c ../../src/game_state.c ../../src/game_data.c ../../src/anim_track.c ../../src/juice_math.c test_stubs.c
SBD_TARGET = test_sidebar

CHROME_SRCS = test_subpage_chrome.c ../../src/ui/ui.c ../../src/ui/ui_def.c test_stubs.c
CHROME_TARGET = test_subpage_chrome
# ui_common.c, screen/pause.c, screen/runinfo.c and screen/endgame.c are
# #included textually by this test (it asserts on the trees the shipping builders
# produce), so they are prerequisites but NOT compile inputs: without them here,
# editing one left a stale binary and the suite silently kept passing against the
# old code (#1490, #1650 for runinfo.c, #2453 for endgame.c).
$(CHROME_TARGET): ../../src/ui/ui_common.c ../../src/screen/pause.c ../../src/screen/runinfo.c ../../src/screen/endgame.c

SETS_SRCS = test_settings_components.c ../../src/ui/ui.c test_stubs.c
SETS_TARGET = test_settings_components
# ui_common.c and ui_settings.c are #included textually by this test (it asserts
# on the tree ui_build_settings_screen() builds), so they are prerequisites but NOT
# compile inputs: without them here, editing either left a stale binary and the
# suite silently kept passing against the old code (#1490).
$(SETS_TARGET): ../../src/ui/ui_common.c ../../src/ui/ui_settings.c

RSU_SRCS = test_run_setup_components.c ../../src/ui/ui.c ../../src/ui/ui_def.c ../../src/game_util.c ../../src/game_data.c test_stubs.c
RSU_TARGET = test_run_setup_components
# ui_common.c and ui_run_setup.c are #included textually by this test; without
# them as prerequisites an edit to either left a stale binary (#1490).
$(RSU_TARGET): ../../src/ui/ui_common.c ../../src/ui/ui_run_setup.c

# #1515/#1332 host repro: does the run_setup tree build and lay out on the host?
RSD_SRCS = test_run_setup_def.c ../../src/ui/ui_run_setup.c ../../src/ui/ui.c \
           ../../src/ui/ui_def.c ../../src/game_util.c ../../src/game_data.c test_stubs.c \
           test_run_setup_stubs.c
RSD_TARGET = test_run_setup_def
$(RSD_TARGET): CFLAGS += -g -O0
$(RSD_TARGET): $(RSD_SRCS)
	$(CC) $(CFLAGS) -o $(RSD_TARGET) $(RSD_SRCS) $(LDFLAGS)

# #1501 part 2: the cashout def table gets the same declared-fill invariant as
# run_setup_def. sidebar.c is linked for ui_build_sidebar (the draw call chain
# in ui_cashout_draw references it; only the build path is exercised here).
# test_cashout_components.c TEXTUALLY INCLUDES ui_cashout.c, so the explicit
# dep below is what makes a ui_cashout.c edit rebuild the test — without it a
# mutated source "passes" against a stale binary.
# #2022: the four render-test slots added for the in-run substages that had none.
# This suite links NO game source — it asserts the enum values the slot table
# depends on (from game_types.h, via global.h) and reads src/main.c to confirm each
# slot still has the explicit `#elif` arm naming its substage. The pixel half of a
# slot is a golden's job and needs the runtime this environment does not have; what
# is checkable here is that each slot NAMES the substage it claims, which a golden
# cannot see.
RSLOT_SRCS = test_render_slots.c test_stubs.c
RSLOT_TARGET = test_render_slots
$(RSLOT_TARGET): $(RSLOT_SRCS) ../../src/main.c

# #2036: util_cards.c held the special-card suit/rank rules (Stone never a suit,
# Wild always, Smeared Joker parity, the ace-low straight, the Stone-rank -1 sort)
# and was linked by no test target. Links the REAL file; the Smeared Joker paths
# are driven by a strong game_util_has_joker_type overriding test_stubs.c's weak
# stub, so those branches are exercised rather than assumed.
UC_SRCS = test_util_cards.c ../../src/util_cards.c ../../src/util_deck.c test_stubs.c
UC_TARGET = test_util_cards
$(UC_TARGET): $(UC_SRCS)
	$(CC) $(CFLAGS) -o $(UC_TARGET) $(UC_SRCS) $(LDFLAGS)

# #2056: the hand evaluators #2036 deliberately left, because they read
# g_game_state and needed a fixture. The fixture writes the real struct, so the
# suite tracks the layout the shipping code depends on. Links the REAL
# util_cards.c plus the real util_deck.c (game_util_is_card_face lives there, and
# a stub would hide the Stone/Pareidolia branches of the scoring-face
# evaluator). Four Fingers / Shortcut / Smeared Joker / Pareidolia are driven
# through a strong game_util_has_joker_type.
PE_SRCS = test_poker_evaluation.c ../../src/util_cards.c ../../src/util_deck.c test_stubs.c
PE_TARGET = test_poker_evaluation
$(PE_TARGET): $(PE_SRCS)
	$(CC) $(CFLAGS) -o $(PE_TARGET) $(PE_SRCS) $(LDFLAGS)

CO_SRCS = test_cashout_components.c ../../src/ui/sidebar.c ../../src/ui/ui.c ../../src/ui/ui_def.c ../../src/ui/panel.c ../../src/game_state.c ../../src/game_data.c ../../src/anim_track.c ../../src/juice_math.c ../../src/game_util.c ../../src/util_boss.c test_stubs.c
CO_TARGET = test_cashout_components
$(CO_TARGET): $(CO_SRCS) ../../src/ui/ui_cashout.c

# util_deck.c is unity-included from game_util.c — same source list as GU_TARGET
RNG_SRCS = test_rng_determinism.c ../../src/game_util.c test_stubs.c ../../src/game_data.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c
RNG_TARGET = test_rng_determinism

# #994: screen shake + jiggle + rumble — pure math (shake_math.c) + the
# stateful accumulator/tick (draw_core.c, same host link set as test_texture_mapping)
SHAKE_SRCS = test_shake.c ../../src/shake_math.c ../../src/draw_core.c ../../src/lazy_tex.c test_stubs.c ../../src/game_data.c
SHAKE_TARGET = test_shake
$(SHAKE_TARGET): CFLAGS += -Wno-implicit-function-declaration

BG_SRCS = test_bg_tune.c ../../src/bg_tune.c ../../src/anim_track.c test_stubs.c
BG_TARGET = test_bg_tune

# #2817: which background each stage draws. draw_stage_bg.c was linked by no host
# suite, which is why the boss and pack arms could be absent for a month unnoticed.
DSBG_SRCS = test_draw_stage_bg.c ../../src/draw_stage_bg.c ../../src/bg_tune.c ../../src/anim_track.c test_stubs.c
DSBG_TARGET = test_draw_stage_bg

DDL_SRCS = test_debug_log.c ../../src/debug_log.c test_stubs.c
DDL_TARGET = test_debug_log

DGP_SRCS = test_draw_gameplay.c ../../src/draw_gameplay.c ../../src/lazy_tex.c ../../src/draw_core.c ../../src/card_render.c ../../src/card_render_atlas.c ../../src/idle_motion.c ../../src/edition_sheen.c ../../src/undiscovered.c ../../src/soul_float.c ../../src/game_util.c ../../src/game_data.c ../../src/tag_data.c ../../src/util_shop.c test_stubs.c
DGP_TARGET = test_draw_gameplay

# #1286: procedural texture generators — vignette/tile/panel/bevel/rr/missing
# No test_stubs.c: test_graphics_procedural.c provides its own texture globals
# and swizzle/memalign/dcache stubs (stubs.c has no graphics_procedural stubs).
GP_SRCS = test_graphics_procedural.c ../../src/graphics_procedural.c ../../src/texture_stats.c
GP_TARGET = test_graphics_procedural

# #1279: shop screen slot geometry — tree path (ui_set_id) + SVG fallback,
# uniform 40px stride. Links shop.c + ui.c (ui_find_by_id) + game_data.
# #2551: the suite now calls the REAL ui_build_shop(), so it needs the builder's
# link set — the same delta SHTREE carries. Before, it hand-built a tree and
# asserted slot geometry against it, which is the #2548 trap in miniature: a
# suite that never calls the builder cannot see the screen's own layout.
SHOPSCR_SRCS = test_shop_screen.c test_stubs.c ../../src/screen/shop.c ../../src/ui/ui.c ../../src/ui/panel.c ../../src/ui/sidebar.c ../../src/anim_track.c ../../src/juice_math.c ../../src/game_data.c ../../src/game_util.c ../../src/util_boss.c
SHOPSCR_TARGET = test_shop_screen
DWSHOP_SRCS = test_draw_shop.c test_draw_shop_stubs.c test_stubs.c ../../src/screen/shop.c ../../src/ui/ui.c ../../src/ui/panel.c ../../src/game_data.c \
              ../../src/game_util.c
DWSHOP_TARGET = test_draw_shop

# menu.c is the worst-covered file in the host suite at 1.2% (160 lines, #1930).
# #1939 exercises game_draw_menu() directly — the real function, not a stub — over a
# hand-built stub root and a recording stub set that mirrors test_draw_shop_stubs.c.
# MD drives the real draw path; the suite asserts on call trace and on the globals the
# draw path writes (title-card alpha/scale, logo alpha, g_menu_entry_tick).
# Naming matters here: check_test_targets.sh keys off *_SRCS to decide which
# variables build a suite, so a `MDSRCS` would be the one block that never enters
# the reachability guard (#1939).
MD_SRCS = test_menu_draw.c test_menu_stubs.c test_stubs.c ../../src/screen/menu.c
MD_TARGET = test_menu_draw

# #1948: the bottom-rail zone→node mapping in input_game.c. That mapping is a pair
# of hard-coded ids (81 Rank / 82 Suit / 83 Play / 84 Discard) and a ui_set_id()
# call in ingame.c, and nothing connects the two — a renumber on either side makes
# ui_find_by_id() return NULL and focus silently stops following the input while
# every golden frame still matches. IRAIL links BOTH real files (input_game.c and
# the real ui_build_run_ui()) so the assertion is that the two halves agree.
# Link set is IG_SRCS (the real ingame.c + its tree deps) plus the real input file.
IRAIL_SRCS = test_input_rail.c ../../src/input/input_game.c ../../src/input_nav.c \
             ../../src/screen/ingame.c ../../src/hand_layout.c ../../src/ui/sidebar.c ../../src/ui/ui.c ../../src/ui/panel.c \
             ../../src/game_state.c ../../src/game_data.c ../../src/anim_track.c \
             ../../src/game_util.c ../../src/util_boss.c ../../src/juice_math.c \
             test_stubs.c
IRAIL_TARGET = test_input_rail
# Same reason as IMX: input_game.c's shop *avail predicates are static in
# util_shop.c, and screen/runinfo.c's scroll global is not in this link set.
$(IRAIL_TARGET): CFLAGS += -DVISIBLE_HAND_ROWS=10 -include test_input_matrix_preamble.h

# ui_build_shop() is the one part of shop.c no host suite exercised (#1930):
# test_draw_shop.c drives the draw path over a hand-built stub root, and
# test_shop_screen.c links only the slot helpers. SHTREE drives the REAL
# builder — the stub set is the same one DWSHOP uses, and the suite asserts it
# is observing a built tree rather than a stub before it trusts anything inside.
# #2466: SHTREE now links the REAL sidebar, because it asserts the composition
# of the tree the builder produces (the sidebar's frame and each widget/value
# pair). SHOP_WITH_REAL_SIDEBAR suppresses the no-op stubs in
# test_draw_shop_stubs.c for this target only; the other suites sharing that
# stub file keep them. anim_track.c supplies the money count-up primitives.
SHTREE_SRCS = test_shop_builder.c test_draw_shop_stubs.c test_stubs.c ../../src/screen/shop.c ../../src/ui/ui.c ../../src/ui/panel.c ../../src/ui/sidebar.c ../../src/anim_track.c ../../src/juice_math.c ../../src/game_data.c ../../src/game_util.c ../../src/util_boss.c
SHTREE_TARGET = test_shop_builder
$(SHTREE_TARGET): CFLAGS += -DSHOP_WITH_REAL_SIDEBAR

# #2062: the focus-routing layer of shop.c. SHTREE above pins the tree's
# IDENTITY (ids 430/431, userdata 400/410/150/151, rebuild idempotence) and
# never touches focus — `grep -c focus test_shop_builder.c` is 0. That is the
# layer #2040, #1846, #1783 and #2024 all shipped in. SHFOCUS drives the same
# real builder over the same stub set and asserts what is invisible in a frame:
# the focus ORDER and its wrap, that no two nodes in the whole tree share an
# id, that ui_update_shop() resolves SHOP_REROLL/SHOP_NEXT_ROUND to the right
# button, that the zones owning no button light nothing (the #2040 shape), and
# that the reroll button reports affordability on both sides of the branch.
SHFOCUS_SRCS = test_shop_focus.c test_draw_shop_stubs.c test_stubs.c ../../src/screen/shop.c ../../src/ui/ui.c ../../src/ui/panel.c ../../src/game_data.c
SHFOCUS_TARGET = test_shop_focus

# #1280: ingame run-UI build/update — counter wiring, hand warning color,
# Play/Discard enable-disable. Links ingame.c + sidebar.c + ui.c + game_state.
IG_SRCS = test_ingame_screen.c ../../src/screen/ingame.c ../../src/ui/sidebar.c ../../src/ui/ui.c ../../src/ui/panel.c ../../src/game_state.c ../../src/game_data.c ../../src/anim_track.c ../../src/game_util.c ../../src/util_boss.c ../../src/juice_math.c ../../src/hand_layout.c test_stubs.c
IG_TARGET = test_ingame_screen

# #2473: the hand layout's public interface (index/count/area -> base slot).
# Pure functions, so this suite links only the module — the clamp, the
# parabola and the spread are the module's contract, not re-encoded here.
HLAY_SRCS = test_hand_layout.c ../../src/hand_layout.c test_stubs.c
HLAY_TARGET = test_hand_layout

# #2473: the sequence seam — step update (event_run) and draw together and
# assert the ordered list of painted transforms. It links the REAL screen draw,
# game.c's arrange path and entity_event.c, so the deal flip's writes and the
# draw's reads are both in the observation. The heavy-draw symbols are stubbed
# in the test; game_draw_card_body is the observation point.
# #2499: the cycling case drives the REAL hand-swap coroutine
# (automated_event_hand_card_swap, events_actions.c) so "focus or held button"
# is asserted against shipping code rather than a re-encoded swap. That is the
# events children set AE/CCK already link, plus save_* because
# events_actions_generic.c's stack release calls into the run-save helpers.
SEQ_SRCS = test_hand_sequence.c ../../src/screen/ingame.c ../../src/ui/panel.c ../../src/hand_layout.c ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_poker_eval.c ../../src/game_shop.c ../../src/game_state.c ../../src/game_util.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/ui/ui.c ../../src/ui/ui_scoring.c ../../src/ui/ui_def.c ../../src/ui/sidebar.c ../../src/util_boss.c ../../src/anim_track.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c ../../src/shake_math.c ../../src/automated_events.c ../../src/util_shop.c ../../src/save.c ../../src/save_run.c ../../src/save_highscores.c ../../src/save_collection.c ../../src/save_settings.c ../../src/save_profile.c $(EVENTS_CHILDREN) test_stubs.c
SEQ_TARGET = test_hand_sequence
# draw_gameplay.c relies on unity include order (global.h before it); the
# preamble provides global.h + the bare decls draw_core.c defines TU-locally.
$(DGP_TARGET): CFLAGS += -include test_draw_gameplay_preamble.h
# #2009: same unity-include problem as DGP (draw_gameplay.c relies on
# global.h being included first).
$(MBUD_TARGET): CFLAGS += -include test_draw_gameplay_preamble.h

IDLE_SRCS = test_idle_motion.c ../../src/idle_motion.c test_stubs.c
IDLE_TARGET = test_idle_motion

# #914: juice primitive — pure math + the event-level lifecycle (entity_event.c
# links on host, same as the automated-events suite)
JUICE_SRCS = test_juice.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c
JUICE_TARGET = test_juice

# #995: sustain-loop juice — the per-joker 0.8 s re-juice tick (joker_sustain.c)
# + the juice event lifecycle (entity_event.c), same link set as JUICE_SRCS
SUSTAIN_SRCS = test_juice_until.c ../../src/joker_sustain.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c
SUSTAIN_TARGET = test_juice_until

# #1245: card batch phases — body/edition split parity + cached deck counts.
# Link set mirrors SL_SRCS (game_add/remove_card_to_full_deck, joker hints)
# plus the render files (card_render_atlas split, draw_core registry).
CB_SRCS = test_card_batch.c ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_poker_eval.c ../../src/game_shop.c ../../src/game_state.c ../../src/game_util.c ../../src/ini.c ../../src/save.c ../../src/save_run.c ../../src/save_highscores.c ../../src/save_collection.c ../../src/save_settings.c ../../src/save_profile.c ../../src/ui/ui.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/anim_track.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c ../../src/card_render_atlas.c ../../src/draw_core.c ../../src/lazy_tex.c ../../src/idle_motion.c test_stubs.c ../../src/hand_layout.c
CB_TARGET = test_card_batch

# #918: dissolve/materialize burn — event-level lifecycle (entity_event.c)
DISSOLVE_SRCS = test_dissolve.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c
DISSOLVE_TARGET = test_dissolve

# #841: flip on use — event-level lifecycle (entity_event.c)
POP_SRCS = test_pop_up_card.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c
POP_TARGET = test_pop_up_card

# #1596: flip on reveal / deal — event-level lifecycle (entity_event.c), same
# link set as POP_SRCS: the face swap is card state, so the suite needs no more
# than the event module and a struct Card.
FLC_SRCS = test_flip_card.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c
FLC_TARGET = test_flip_card

# #915: hover feedback — focus-enter state machine + draw resolver + the
# juice/sound firing (entity_event.c + juice_math.c link on host; the strong
# audio_play_sfx in the test counts paper-sound calls over the weak stub)
HOVER_SRCS = test_hover.c ../../src/hover_feedback.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c
HOVER_TARGET = test_hover

# #917: undiscovered '?' wobble — pure math + discovery flags + cell/UV lookup
UND_SRCS = test_undiscovered.c ../../src/undiscovered.c ../../src/game_util.c ../../src/game_data.c ../../src/tag_data.c ../../src/util_shop.c test_stubs.c
UND_TARGET = test_undiscovered

# #1273: generic event helpers — stack set/push/pop/is_active + first-selected
EAG_SRCS = test_events_actions_generic.c ../../src/events_actions_generic.c test_stubs.c
EAG_TARGET = test_events_actions_generic

# NOTE: *_SRCS/*_TARGET vars MUST live here (before first use) — GNU make
# expands rule prerequisites at parse time, so vars defined after the
# `all` rule expand empty and their suites silently skip the build (#1293).
# #1272: blind/booster application paths — same TU as EACT minus the EACT driver
EBB_SRCS = test_events_actions_blind_booster.c $(filter-out test_events_actions.c,$(EACT_SRCS))
EBB_TARGET = test_events_actions_blind_booster
# #1274: cashout interest caps — same TU as EACT minus the EACT driver
ECO_SRCS = test_events_cashout.c $(filter-out test_events_actions.c,$(EACT_SRCS))
ECO_TARGET = test_events_cashout
# #1271: shop-buy application paths — same TU as EACT minus the EACT driver
# #2122: a live pop/shake must not outlive its joker slot. Links the real
# entity_event.c and the real game_remove_joker(), so the rail-shift repair
# is exercised rather than restated.
EEJS_SRCS = test_entity_event_joker_stale.c ../../src/entity_event.c ../../src/game_items.c ../../src/game_util.c ../../src/game_state.c ../../src/game_data.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c
EEJS_TARGET = test_entity_event_joker_stale
# #2131: every draw-targeted event family must re-resolve its draw across a
# joker-rail shift, not just SHAKE and POP. Same link set as EEJS -- the real
# entity_event.c plus the real game_remove_joker(), so the repair under test is
# exercised rather than restated.
EEDR_SRCS = test_entity_event_draw_reresolve.c ../../src/entity_event.c ../../src/game_items.c ../../src/game_util.c ../../src/game_state.c ../../src/game_data.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c
EEDR_TARGET = test_entity_event_draw_reresolve
ESB_SRCS = test_events_actions_shop_buy.c $(filter-out test_events_actions.c,$(EACT_SRCS))
ESB_TARGET = test_events_actions_shop_buy

# #920: edition sheen — pure alpha/color-sine modulation, no render pipeline
SHEEN_SRCS = test_edition_sheen.c ../../src/edition_sheen.c test_stubs.c
SHEEN_TARGET = test_edition_sheen

# #919: soul/legendary float — pure math + classification (idle_motion pattern)
# #2877: the deck preview's geometry. Header-only, so it needs no src TU — the
# point is to pin numbers the offscreen draw and the input mapping share.
DIG_SRCS = test_deck_info_geometry.c test_stubs.c
DIG_TARGET = test_deck_info_geometry

$(DIG_TARGET): $(DIG_SRCS)
	$(CC) $(CFLAGS) -o $(DIG_TARGET) $(DIG_SRCS) $(LDFLAGS) -lm

# #2675: display configuration is a pure header so the host can assert the
# buffer offsets, stride, viewport and projection offsets without a GE.
DCFG_SRCS = test_display_config.c
DCFG_TARGET = test_display_config

$(DCFG_TARGET): $(DCFG_SRCS)
	$(CC) $(CFLAGS) -o $(DCFG_TARGET) $(DCFG_SRCS) $(LDFLAGS) -lm

SOUL_SRCS = test_soul_float.c ../../src/soul_float.c ../../src/game_data.c test_stubs.c
SOUL_TARGET = test_soul_float

# #921: explode rip — pure wiggle math (juice_math.c) + event-level lifecycle
# (entity_event.c; the burst/shake fire through the weak stubs' counters)
EXPLODE_SRCS = test_explode.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c
EXPLODE_TARGET = test_explode

# #998: glass-card shatter — event-level lifecycle (entity_event.c; the shard
# burst fires through the weak stubs' counter)
SHATTER_SRCS = test_shatter.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c
SHATTER_TARGET = test_shatter

# #1061: event-queue force-eviction — fill past MAX_EVENTS with juice/explode/
# show-number events and assert no stale visual state after eviction
# (entity_event.c + juice_math.c on host, same link set as JUICE_SRCS)
EVICT_SRCS = test_event_eviction.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c
EVICT_TARGET = test_event_eviction

# #1390: the -1 card_index sentinel ("no card") must not index the hand /
# played-hand / joker arrays in event_init_show_number — UBSan-only on
# Linux before the guard (entity_event.c on host, same link set as EVICT_SRCS)
FLT_SRCS = test_score_floater_card.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c
FLT_TARGET = test_score_floater_card

# #921: params-aware particles — real particles.c + game_util.c (cosmetic RNG
# stream); global.h via preamble so the standalone particles.c TU sees the
# full API (same -include pattern as test_draw_gameplay)
PARTICLES_SRCS = test_particles.c ../../src/particles.c ../../src/game_util.c ../../src/game_data.c test_stubs.c
PARTICLES_TARGET = test_particles
$(PARTICLES_TARGET): CFLAGS += -include test_particles_preamble.h

# PSP-166: buffoon pack NO_HAND render — real game_init_booster_items +
# ui_build/ui_update_booster_open on host; asserts pick-slot nodes visible.
BOOST_SRCS = test_booster_open.c ../../src/screen/booster.c ../../src/ui/ui_builders.c ../../src/hover_feedback.c ../../src/particles.c ../../src/draw_gameplay.c ../../src/lazy_tex.c ../../src/draw_core.c ../../src/card_render.c ../../src/card_render_atlas.c ../../src/idle_motion.c ../../src/edition_sheen.c ../../src/undiscovered.c ../../src/soul_float.c ../../src/ui/ui.c ../../src/ui/ui_def.c ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_poker_eval.c ../../src/game_shop.c ../../src/game_state.c ../../src/game_util.c ../../src/util_shop.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/anim_track.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c ../../src/save_profile.c test_stubs.c ../../src/hand_layout.c
BOOST_TARGET = test_booster_open
$(BOOST_TARGET): CFLAGS += -include test_particles_preamble.h

# #821: endless mode — chip formula (game.c) + win-panel endless button
# (screen/endgame.c) + endless→shop transition (game_state.c)
ENDLESS_SRCS = test_endless.c ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_poker_eval.c ../../src/game_shop.c ../../src/game_state.c ../../src/game_util.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/ui/ui.c ../../src/ui/ui_common.c ../../src/ui/ui_scoring.c ../../src/ui/ui_def.c ../../src/screen/endgame.c ../../src/anim_track.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_stubs.c ../../src/hand_layout.c
ENDLESS_TARGET = test_endless

# #1013: played-hand placement — game.c position funcs + real arrange lerp
# (entity_event.c); asserts the played spread and scored row center on the
# play area and the lerp settles exactly at the final positions.
PH_SRCS = ../../src/game.c ../../src/ui/panel.c ../../src/game_data.c ../../src/game_items.c ../../src/game_poker_eval.c ../../src/game_shop.c ../../src/game_state.c ../../src/game_util.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/ui/ui.c ../../src/ui/ui_scoring.c ../../src/ui/ui_def.c ../../src/anim_track.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c test_played_hand_placement.c test_stubs.c ../../src/hand_layout.c
PH_TARGET = test_played_hand_placement

# #1010: movement-tween spring — pure math (move_math.c) + event-level
# lifecycle (entity_event.c), same link set as JUICE_SRCS
# (g) drives EVENT_ARRANGE_CARDS HAND → game.c position funcs: link the same
# game set as PH_SRCS so finals are real (not the weak empty stub).
MOVE_SRCS = test_move.c ../../src/game.c ../../src/game_data.c ../../src/game_items.c ../../src/game_poker_eval.c ../../src/game_shop.c ../../src/game_state.c ../../src/game_util.c ../../src/tag.c ../../src/tag_data.c ../../src/challenge.c ../../src/ui/ui.c ../../src/ui/ui_scoring.c ../../src/ui/ui_def.c ../../src/anim_track.c ../../src/entity_event.c ../../src/move_math.c ../../src/juice_math.c ../../src/shake_math.c test_stubs.c ../../src/hand_layout.c
MOVE_TARGET = test_move

# UI pool exhaustion (#1252): builders must return NULL gracefully when the
# pool is exhausted instead of dereferencing. Links ui.c directly.
POOL_SRCS = test_ui_pool.c ../../src/ui/ui.c test_stubs.c
POOL_TARGET = test_ui_pool

# GH #1334: the screen lifecycle owner (src/ui/ui_screen.c) — which screen is
# built, when it is destroyed, and that stage/sub_stage/overlay agree. The router
# is linked for real; every screen builder and screen root is stubbed by the test
# (it asserts on lifetime, not on any screen's contents).
ROUTER_SRCS = test_ui_screen_router.c ../../src/ui/ui_screen.c test_stubs.c
ROUTER_TARGET = test_ui_screen_router

# ── Single suite enumeration ────────────────────────────────────────────
# ONE list is the source of truth for all:, run: and clean:. Every suite is
# added here (plus its *_SRCS/*_TARGET vars and build rule above); the three
# targets derive from it instead of hand-maintained parallel enumerations —
# the #857 regression (1b3a1e3 wired JE/EACT, b028005 dropped the wiring
# while the files survived) can never silently drop a suite again.
#
# ORDER MATTERS: every *_SRCS/*_TARGET block must sit ABOVE this line. make
# expands the `all:` prerequisites at parse time, so a block defined after that
# line expands to nothing and its suite is never built, while the `run:` loop
# (expanding later, in the recipe) still executes the missing binary and
# reports "./test_x: No such file or directory". `make check-test-targets`
# enforces this; the #1293 fix and the #1323 follow-up both had to move blocks
# up here for exactly this reason.

# GH #1331: pins the four swizzle copies (src/swizzle.c x2, and one per
# texture tool) against each other, via tests/unit/swizzle_ref.py.
SW_SRCS = test_swizzle_parity.c ../../src/swizzle.c
SW_TARGET = test_swizzle_parity

# GH #1326: pins the ONE quantisation implementation (src/quant.c) to the
# Python module both bakers import (tools/texture_quant.py), via
# tests/unit/quant_ref.py.
QT_SRCS = test_quant_parity.c ../../src/quant.c
QT_TARGET = test_quant_parity

# GH #1331 — the one asset root decision (src/asset_root.c)
AR_SRCS = test_asset_root.c ../../src/asset_root.c
AR_TARGET = test_asset_root

# Pipeline verification: re-derives a committed carray tile from its source PNG
# through src/quant.c (runtime) + src/swizzle.c (the GE swizzle) and checks the
# baked .rodata matches — so a corrupt source or a tool drift fails make test.
TP_SRCS = test_texture_pipeline.c ../../src/quant.c ../../src/swizzle.c
TP_TARGET = test_texture_pipeline

# GH #1330: the one memoisation mechanism (src/lazy_tex.c) that replaced the
# four ad-hoc lazy-load guards in the draw/UI code. Pure state machine.
LT_SRCS = test_lazy_tex.c ../../src/lazy_tex.c
LT_TARGET = test_lazy_tex

# #1281: ui_builders constants + ui_strpool_fmt.
# The #1310 merge kept $(UIB_TARGET) in TEST_TARGETS but dropped this block, so
# the suite was silently skipped — never built, never run. Restored here, with
# the two faults the original block had fixed: the rule was missing (make fell
# back to its built-in `%: %.c`, linking only the test file), and UIB_SRCS
# omitted ../../src/ui/ui_builders.c, so _ui_strpool_fmt was undefined.
UIB_SRCS = test_ui_builders.c ../../src/ui/ui_builders.c ../../src/ui/ui.c ../../src/lazy_tex.c ../../src/game_data.c test_stubs.c
UIB_TARGET = test_ui_builders

# #2057: focus routing for src/screen/runinfo.c and the collection browser
# (ui_build_collection / ui_coll_build_* in src/ui/ui_builders.c — there is no
# src/screen/collection.c). Both decide which node gets focus and what identity
# it carries, which a committed golden cannot see: runinfo:8 is a real golden
# and would still match with the focus order inverted. ui_builders.c is already
# linked by UIB/BOOST for ui_strpool_fmt and ui_sort_layer_walk, but neither
# target calls the collection builders, so those were genuinely unrun.
CRF_SRCS = test_collection_runinfo_focus.c ../../src/screen/runinfo.c ../../src/ui/ui_builders.c ../../src/ui/ui_common.c ../../src/ui/ui.c ../../src/ui/ui_def.c ../../src/ui/ui_menu.c ../../src/game_data.c ../../src/game_util.c ../../src/lazy_tex.c ../../src/save_collection.c ../../src/tag_data.c test_stubs.c
CRF_TARGET = test_collection_runinfo_focus

# #2033: focus routing for the two screen builders that really had no host
# coverage. stats.c is linked by nothing. pause.c appears in this Makefile only
# as a PREREQUISITE of CHROME (it is #included textually by the unity build in
# main.c, not compiled by any suite), so a name-based audit exonerates it while
# nothing actually builds it. runinfo.c is NOT in scope: #2057's CRF suite above
# already links it and asserts these same three properties.
SPF_SRCS = test_stats_pause_focus.c ../../src/screen/stats.c ../../src/screen/pause.c ../../src/ui/ui.c ../../src/ui/ui_def.c ../../src/ui/ui_common.c ../../src/game_data.c ../../src/game_util.c ../../src/lazy_tex.c test_stubs.c
SPF_TARGET = test_stats_pause_focus

# Explicit rule: without one make falls back to the built-in `%: %.c`, which
# links only the test file, and the suite fails to link on g_game_state and the
# six globals below are stripped by --gc-sections. Declared AFTER the _SRCS
# block above — a rule written before it expands to an empty target and make
# silently uses the built-in again (#2057 records the same trap for CRF).
$(SPF_TARGET): $(SPF_SRCS)
	$(CC) $(CFLAGS) -o $(SPF_TARGET) $(SPF_SRCS) $(LDFLAGS) -lm

# #2057: explicit rule (the suite needs -lm for the strpool/format paths pulled in
# by ui_builders.c). Without a rule make falls back to the built-in `%: %.c`, which
# links only the test file — the six globals below are stripped by
# --gc-sections and the link fails.
$(CRF_TARGET): $(CRF_SRCS)
	$(CC) $(CFLAGS) -o $(CRF_TARGET) $(CRF_SRCS) $(LDFLAGS) -lm

# #2809: the profile and language overlay builders were inside #ifndef HOST_TEST,
# so nothing could build them and their layout was judged from frames alone. The
# builders now compile under HOST_TEST; this suite asserts the natural-height
# panel is centred rather than flush with the top. Same link set as CRF (the real
# ui_builders.c + ui_common.c, with game state from test_stubs.c).
OC_SRCS = test_overlay_centering.c ../../src/ui/ui_builders.c ../../src/ui/ui_common.c \
          ../../src/ui/ui.c ../../src/ui/ui_def.c ../../src/ui/ui_menu.c \
          ../../src/game_data.c ../../src/game_util.c ../../src/lazy_tex.c \
          ../../src/save_collection.c test_stubs.c
OC_TARGET = test_overlay_centering

$(OC_TARGET): $(OC_SRCS)
	$(CC) $(CFLAGS) -o $(OC_TARGET) $(OC_SRCS) $(LDFLAGS) -lm

# #1282: strip_color_tags + bg_tune table lookups
DUI_SRCS = test_draw_ui.c ../../src/draw_ui.c ../../src/bg_tune.c ../../src/game_data.c test_stubs.c
DUI_TARGET = test_draw_ui

# #1284: audio mixer + SFX + buffer state. #2072: this now links the REAL
# src/audio.c — it previously defined local models of audio_stop, audio_play_ogg,
# audio_play_sfx and audio_play_sfx_pitched, and THOSE HAD ALREADY DRIFTED (#1964
# moved the real SFX body into audio_play_sfx_pitched_from behind an emitter
# label; the copies still inlined the pre-#1964 code and the suite kept passing).
# -Istubs is the same vorbis shim AOGB uses: the host has no libvorbis, and
# without a header for it audio.c cannot be COMPILED here at all. The ov_ and
# archive_ entry points audio.c references are weak stubs in the suite; the
# functions under test are the real ones.
AUD_SRCS = test_audio.c ../../src/audio.c ../../src/game_data.c test_stubs.c
AUD_TARGET = test_audio

# The rule must come AFTER the definitions above: a rule written before them
# expands to an empty target and make silently falls through to a built-in rule.
$(AUD_TARGET): CFLAGS += -Istubs
$(AUD_TARGET): $(AUD_SRCS)
	$(CC) $(CFLAGS) -o $(AUD_TARGET) $(AUD_SRCS) $(LDFLAGS) -lm

# #2063: the OGG callback bounds contract, against the REAL src/audio.c.
# test_audio.c (#1284) covers these four callbacks by COPYING them out of
# audio.c by hand, so it agrees with the source by construction and cannot
# observe it changing — and src/audio.c itself was linked by no target. This
# suite links the real translation unit. -Istubs supplies the vorbis/vorbisfile.h
# shim: the host has no libvorbis, and without a header for it audio.c cannot
# even be COMPILED here, which is the root reason it was untestable. The ov_
# entry points are weak stubs in the suite; the callbacks are the real ones.
AOGB_SRCS = test_audio_ogg_bounds.c ../../src/audio.c ../../src/game_data.c test_stubs.c
AOGB_TARGET = test_audio_ogg_bounds

# -Istubs is the whole reason this suite can exist. src/audio.c includes
# <vorbis/vorbisfile.h>, the host has no libvorbis, and without a header for it
# the translation unit cannot be compiled on the host at all — so it was linked
# by no test target and its callbacks were only ever tested as hand-copied
# duplicates. stubs/vorbis/vorbisfile.h declares what audio.c needs to compile;
# the ov_ entry points it calls are weak stubs in the suite. The rule must come
# after the definitions above: a rule written before them expands to an empty
# target and make silently falls through to a built-in rule.
$(AOGB_TARGET): CFLAGS += -Istubs
$(AOGB_TARGET): $(AOGB_SRCS)
	$(CC) $(CFLAGS) -o $(AOGB_TARGET) $(AOGB_SRCS) $(LDFLAGS)

# #1964: the sfx_play emitter log must name its emitter. Links no src/*.c on
# purpose — src/audio.c needs PSP headers and the Vorbis decoder — but it does
# include src/sfx_emitter.h, the same header audio.c uses, so the label format
# under test is the shipped one rather than a copy. The suite carries both
# arrangements and asserts the pre-fix one collapses to a single address, which
# is what makes case 1 meaningful rather than decorative.
SFEM_SRCS = test_sfx_emitter_log.c
SFEM_TARGET = test_sfx_emitter_log

# #1283: graphics pure functions (pow2, dither, 8888→4444)
# #2296: convert_8888_to_4444 links the REAL src/quant.c, not a test copy
GFX_SRCS = test_graphics.c ../../src/quant.c ../../src/game_data.c test_stubs.c
GFX_TARGET = test_graphics


# #1481: §5.8 per-letter text effects — drives the production glyph loops
# (src/graphics_text.inc, the same file graphics.c includes) through a quad
# capture, so the assertions describe the shipping submission code.
TEF_SRCS = test_text_effects.c test_stubs.c
TEF_TARGET = test_text_effects

# #2422: the node text seam. Links the REAL ui.c so the assertions describe the
# shipping seam, not an imitation. Observes bounded copy, the ref-buffer alias
# rule, and truncation reporting through ui_text_set()/ui_text_capacity()/
# ui_text_truncations() — never through the storage field.
TSEAM_SRCS = test_text_seam.c ../../src/ui/ui.c test_stubs.c
TSEAM_TARGET = test_text_seam

# #2547: the panel skeleton's rect table and the two regions it paints. The suite
# drives a real tree (build -> layout -> place -> draw), because the contract's
# first acceptance check is about the rects that reach the screen, not about a
# struct the test could read directly.
PANEL_SRCS = test_panel.c ../../src/ui/panel.c ../../src/ui/ui.c ../../src/game_data.c test_stubs.c
PANEL_TARGET = test_panel
$(PANEL_TARGET): $(PANEL_SRCS)
	$(CC) $(CFLAGS) -o $(PANEL_TARGET) $(PANEL_SRCS) $(LDFLAGS) -lm

# #2052: TEST_TARGETS used to be assigned TWICE here, and every new suite appended
# its $(FOO_TARGET) to one of those two shared lines. Five PRs collided in this file
# on 2026-10-02 (#2037, #2039, #2042, #2044, #2048) for that reason alone, and two of
# them lost a second rebase round to it. It was also a silent-drop hazard, not only a
# merge hazard: with two assignments, which list `all:` expanded depended on ordering.
#
# The list is now GENERATED from the *_TARGET definitions above and included here, at
# exactly one place. Adding a suite means adding its own block and running
# `make targets` — there is no shared line left to collide on, and no second
# assignment for the list to disagree with itself.
#
# The generated file spells each entry as a $(X_TARGET) reference rather than a bare
# binary name, which is what lets check_test_targets.sh keep pairing a suite with its
# *_SRCS and its own build rule. A `$(wildcard test_*.c)` would not: that line would
# hold no references at all, and the checker would report all 92 suites as unwired.
# See gen_targets_mk.sh for the measurement.
#
# Regenerate after editing any suite block. `make check-test-targets` is the gate that
# fails if the checked-in list and the blocks disagree.
include targets.mk

# #1501 part 2 adds CO_TARGET; union of main's list and the branch's.
# #2009: per-frame draw-work budget for the motion flows. Reuses draw_core.c
# (which defines the #1521 counters) and the same weak-stub set as DGP, so the
# flows can be driven headlessly and measured in work rather than milliseconds.
MBUD_SRCS = test_motion_budget.c ../../src/draw_gameplay.c ../../src/lazy_tex.c ../../src/draw_core.c ../../src/card_render.c ../../src/card_render_atlas.c ../../src/idle_motion.c ../../src/edition_sheen.c ../../src/undiscovered.c ../../src/soul_float.c ../../src/game_util.c ../../src/game_data.c ../../src/tag_data.c ../../src/util_shop.c test_stubs.c
MBUD_TARGET = test_motion_budget

# #2030: the two highest-branching handlers in src/input/input_menu.c
# (game_input_update_menu_default, game_input_update_menu_settings). Both are
# static, so every case drives the exported game_input_update_menu() with a real
# button press, the path a player's d-pad takes. Reuses INM's link set: the real
# ui_build_main_menu() builds the tree whose userdata ids the CROSS table reads.
MID_SRCS = test_menu_input_dispatch.c ../../src/input/input_menu.c ../../src/ui/ui.c ../../src/ui/ui_def.c ../../src/ui/ui_menu.c ../../src/screen/menu.c ../../src/screen/credits.c ../../src/game_data.c ../../src/game_util.c ../../src/input_nav.c test_stubs.c
MID_TARGET = test_menu_input_dispatch

# #2098: src/ui/ui_challenges.c (133 lines) reached no host target — it builds
# the whole challenges screen (20 rows, focus list, select/back callbacks) and
# none of it is visible in a captured frame. CHAL links the real builder, the
# real g_challenges[] table from challenge.c (the tree is assembled FROM it, so
# a stubbed table makes every row assertion vacuous) and the real subpage
# helpers from ui_common.c. Only audio / restart / input are stubbed.
CHAL_SRCS = test_challenges_screen.c ../../src/ui/ui_challenges.c ../../src/ui/ui.c \
            ../../src/ui/ui_def.c ../../src/ui/ui_common.c ../../src/challenge.c \
            ../../src/tag.c ../../src/tag_data.c ../../src/game_util.c \
            ../../src/game_data.c ../../src/anim_track.c test_stubs.c
CHAL_TARGET = test_challenges_screen
$(CHAL_TARGET): $(CHAL_SRCS)
	$(CC) $(CFLAGS) -o $(CHAL_TARGET) $(CHAL_SRCS) $(LDFLAGS) -lm

# #2098: src/game_loop.c (154 lines) is the top of the per-frame loop and nothing
# ran it. Its whole contract is order and gating, so the suite is a recording
# one: every collaborator appends to a log and remembers the counter it saw.
#
# input.c is LINKED, not stubbed, because g_pad / g_last_pad are DEFINED there
# (src/externs.h:128) and game_loop.c reads both for its edge decode — a stubbed
# pair would make every cadence assertion grade the test's own arithmetic. That
# takes input.c off #2098's list as a dependency rather than as work.
GL_SRCS = test_game_loop.c ../../src/game_loop.c ../../src/input.c test_stubs.c
GL_TARGET = test_game_loop
$(GL_TARGET): $(GL_SRCS)
	$(CC) $(CFLAGS) -o $(GL_TARGET) $(GL_SRCS) $(LDFLAGS) -lm

# #2519/#2520/#2521: one owner of a corner radius. Drives the REAL ui_draw()
# over nodes with differing corner_r and records the radius each painted
# 9-slice receives; the table rows and reasons are checked too.
RAD_SRCS = test_ui_radius.c ../../src/ui/ui.c test_stubs.c
RAD_TARGET = test_ui_radius
$(RAD_TARGET): $(RAD_SRCS)
	$(CC) $(CFLAGS) -o $(RAD_TARGET) $(RAD_SRCS) $(LDFLAGS) -lm


# `all:` must keep its exact `all: $(TEST_TARGETS)` shape: check_test_targets.sh
# matches it as /^all:[ \t]*\$\(TEST_TARGETS\)/, so an added prerequisite on this
# line reads as "no all rule found" and fails the whole gate. The generated
# tex-manifest dependency is therefore NOT declared here but per-suite on the
# four link sets that need it — see the tex-manifest target below.
all: $(TEST_TARGETS)

$(EX_TARGET): $(EX_SRCS)
	$(CC) $(CFLAGS) -o $(EX_TARGET) $(EX_SRCS) $(LDFLAGS)

$(GU_TARGET): $(GU_SRCS)
	$(CC) $(CFLAGS) -o $(GU_TARGET) $(GU_SRCS) $(LDFLAGS)

$(IN_TARGET): $(IN_SRCS)
	$(CC) $(CFLAGS) -o $(IN_TARGET) $(IN_SRCS) $(LDFLAGS)

$(CAP_TARGET): $(CAP_SRCS)
	$(CC) $(CFLAGS) -o $(CAP_TARGET) $(CAP_SRCS) $(LDFLAGS)

$(JNEG_TARGET): $(JNEG_SRCS)
	$(CC) $(CFLAGS) -o $(JNEG_TARGET) $(JNEG_SRCS) $(LDFLAGS)

$(LAY_TARGET): $(LAY_SRCS)
	$(CC) $(CFLAGS) -o $(LAY_TARGET) $(LAY_SRCS) $(LDFLAGS)


$(TREE_TARGET): $(TREE_SRCS)
	$(CC) $(CFLAGS) -o $(TREE_TARGET) $(TREE_SRCS) $(LDFLAGS)

$(TFIT_TARGET): $(TFIT_SRCS)
	$(CC) $(CFLAGS) -o $(TFIT_TARGET) $(TFIT_SRCS) $(LDFLAGS)

$(SL_TARGET): $(SL_SRCS)
	$(CC) $(CFLAGS) -o $(SL_TARGET) $(SL_SRCS) $(LDFLAGS)

$(SDG_TARGET): $(SDG_SRCS)
	$(CC) $(CFLAGS) -o $(SDG_TARGET) $(SDG_SRCS) $(LDFLAGS)

$(ST_TARGET): $(ST_SRCS)
	$(CC) $(CFLAGS) -o $(ST_TARGET) $(ST_SRCS) $(LDFLAGS)

$(CLU_TARGET): $(CLU_SRCS)
	$(CC) $(CFLAGS) -o $(CLU_TARGET) $(CLU_SRCS) $(LDFLAGS)

$(SC_TARGET): $(SC_SRCS)
	$(CC) $(CFLAGS) -o $(SC_TARGET) $(SC_SRCS) $(LDFLAGS)

$(AE_TARGET): $(AE_SRCS)
	$(CC) $(CFLAGS) -o $(AE_TARGET) $(AE_SRCS) $(LDFLAGS) -lm

# #2475: sequence-clock suite (block above, beside AE). -lm for the spring.
$(CCK_TARGET): $(CCK_SRCS)
	$(CC) $(CFLAGS) -o $(CCK_TARGET) $(CCK_SRCS) $(LDFLAGS) -lm

$(INM_TARGET): $(INM_SRCS)
	$(CC) $(CFLAGS) -o $(INM_TARGET) $(INM_SRCS) $(LDFLAGS)

$(MNC_TARGET): $(MNC_SRCS)
	$(CC) $(CFLAGS) -o $(MNC_TARGET) $(MNC_SRCS) $(LDFLAGS)

$(MID_TARGET): $(MID_SRCS)
	$(CC) $(CFLAGS) -o $(MID_TARGET) $(MID_SRCS) $(LDFLAGS)

$(IMX_TARGET): $(IMX_SRCS)
	$(CC) $(CFLAGS) -o $(IMX_TARGET) $(IMX_SRCS) $(LDFLAGS)

$(GS_TARGET): $(GS_SRCS)
	$(CC) $(CFLAGS) -o $(GS_TARGET) $(GS_SRCS) $(LDFLAGS)

# #2248: build rule for the suite defined above (DWARP_SRCS/DWARP_TARGET live
# before the targets.mk include; see the comment there).
$(DWARP_TARGET): $(DWARP_SRCS)
	$(CC) $(CFLAGS) -o $(DWARP_TARGET) $(DWARP_SRCS) $(LDFLAGS)

$(SP_TARGET): $(SP_SRCS)
	$(CC) $(CFLAGS) -o $(SP_TARGET) $(SP_SRCS) $(LDFLAGS)

$(SFZ_TARGET): $(SFZ_SRCS)
	$(CC) $(CFLAGS) -o $(SFZ_TARGET) $(SFZ_SRCS) $(LDFLAGS)

$(BOST_TARGET): $(BOST_SRCS) ../../src/booster_open_beat.h
	$(CC) $(CFLAGS) -o $(BOST_TARGET) $(BOST_SRCS) $(LDFLAGS)

$(VOUCHER_TARGET): $(VOUCHER_SRCS)
	$(CC) $(CFLAGS) -o $(VOUCHER_TARGET) $(VOUCHER_SRCS) $(LDFLAGS) -lm

$(BE_TARGET): $(BE_SRCS)
	$(CC) $(CFLAGS) -o $(BE_TARGET) $(BE_SRCS) $(LDFLAGS)

# #2627: the ten link sets marked `# #2627` here and below compile
# src/ui/sidebar.c, which #includes generated/tex_geometry.h (two of them
# #include it directly). The edge is declared per suite, on the file rule further
# down: `all:` cannot carry it (check_test_targets.sh parses that line, and make
# ignores an order-only prereq there ahead of its normal ones).
#
# A REAL prerequisite, not order-only: the suite's output depends on the header's
# CONTENTS, so a re-bake that changes a texture size must rebuild the suites that
# read it — and #2087's order-only shape hid exactly that, since make does not
# treat a newer order-only prereq as a reason to rebuild. It costs a no-op build
# nothing (the rule is a file rule, so the header is only regenerated when its own
# inputs move) — measured 1.41 s -> 1.42 s on a warm `make -C tests/unit all`,
# where the two always-.PHONY targets dominate and the delta is noise.
$(BLB_TARGET): $(BLB_SRCS) $(HOST_GEN)/tex_geometry.h  # #2627
	$(CC) $(CFLAGS) -o $(BLB_TARGET) $(BLB_SRCS) $(LDFLAGS)

$(BLD_TARGET): $(BLD_SRCS) $(HOST_GEN)/tex_geometry.h  # #2627
	$(CC) $(CFLAGS) -o $(BLD_TARGET) $(BLD_SRCS) $(LDFLAGS)

$(BL_TARGET): $(BL_SRCS)
	$(CC) $(CFLAGS) -o $(BL_TARGET) $(BL_SRCS) $(LDFLAGS)

$(ES_TARGET): $(ES_SRCS)
	$(CC) $(CFLAGS) -o $(ES_TARGET) $(ES_SRCS) $(LDFLAGS) -lm

# #955: fast deterministic scoring regression — scripted hands vs golden
# chips/mult/score, driven through the real scoring chain (hand detection,
# base tables, per-card chips, score coroutine). ~10ms, no emulator needed.
golden: $(ES_TARGET)
	./$(ES_TARGET)

$(JP_TARGET): $(JP_SRCS)
	$(CC) $(CFLAGS) -o $(JP_TARGET) $(JP_SRCS) $(LDFLAGS)

$(JP2138_TARGET): $(JP2138_SRCS)
	$(CC) $(CFLAGS) -o $(JP2138_TARGET) $(JP2138_SRCS) $(LDFLAGS)

$(JP2308_TARGET): $(JP2308_SRCS)
	$(CC) $(CFLAGS) -o $(JP2308_TARGET) $(JP2308_SRCS) $(LDFLAGS)

$(EBB_TARGET): $(EBB_SRCS)
	$(CC) $(CFLAGS) -o $(EBB_TARGET) $(EBB_SRCS) $(LDFLAGS) -lm

$(ECO_TARGET): $(ECO_SRCS)
	$(CC) $(CFLAGS) -o $(ECO_TARGET) $(ECO_SRCS) $(LDFLAGS) -lm

$(JE_TARGET): $(JE_SRCS)
	$(CC) $(CFLAGS) -o $(JE_TARGET) $(JE_SRCS) $(LDFLAGS) -lm

$(CAE_TARGET): $(CAE_SRCS)
	$(CC) $(CFLAGS) -o $(CAE_TARGET) $(CAE_SRCS) $(LDFLAGS) -lm

$(EACT_TARGET): $(EACT_SRCS)
	$(CC) $(CFLAGS) -o $(EACT_TARGET) $(EACT_SRCS) $(LDFLAGS) -lm
$(EEJS_TARGET): $(EEJS_SRCS)
	$(CC) $(CFLAGS) -o $(EEJS_TARGET) $(EEJS_SRCS) $(LDFLAGS)

$(EEDR_TARGET): $(EEDR_SRCS)
	$(CC) $(CFLAGS) -o $(EEDR_TARGET) $(EEDR_SRCS) $(LDFLAGS)


$(ESB_TARGET): $(ESB_SRCS)
	$(CC) $(CFLAGS) -o $(ESB_TARGET) $(ESB_SRCS) $(LDFLAGS) -lm


$(UILAYOUT_TARGET): $(UILAYOUT_SRCS)
	$(CC) $(CFLAGS) -o $(UILAYOUT_TARGET) $(UILAYOUT_SRCS) $(LDFLAGS)

$(GSHOP_TARGET): $(GSHOP_SRCS)
	$(CC) $(CFLAGS) -o $(GSHOP_TARGET) $(GSHOP_SRCS) $(LDFLAGS)

$(STK_TARGET): $(STK_SRCS)
	$(CC) $(CFLAGS) -o $(STK_TARGET) $(STK_SRCS) $(LDFLAGS)

# draw_core.c calls graphics_load_bmfont_from_file / graphics_create_missing_texture
# which lack declarations in any header — suppress implicit-decl for this target
$(TM_TARGET): CFLAGS += -Wno-implicit-function-declaration
$(TM_TARGET): $(TM_SRCS)
	$(CC) $(CFLAGS) -o $(TM_TARGET) $(TM_SRCS) $(LDFLAGS)

$(CH_TARGET): $(CH_SRCS)
	$(CC) $(CFLAGS) -o $(CH_TARGET) $(CH_SRCS) $(LDFLAGS)

$(TAG_TARGET): $(TAG_SRCS)
	$(CC) $(CFLAGS) -o $(TAG_TARGET) $(TAG_SRCS) $(LDFLAGS) -lm

$(TAGHINT_TARGET): $(TAGHINT_SRCS)
	$(CC) $(CFLAGS) -o $(TAGHINT_TARGET) $(TAGHINT_SRCS) $(LDFLAGS) -lm

$(CE_TARGET): $(CE_SRCS)
	$(CC) $(CFLAGS) -o $(CE_TARGET) $(CE_SRCS) $(LDFLAGS)

$(HS_TARGET): $(HS_SRCS)
	$(CC) $(CFLAGS) -o $(HS_TARGET) $(HS_SRCS) $(LDFLAGS)

$(SETTINGS_TARGET): $(SETTINGS_SRCS)
	$(CC) $(CFLAGS) -o $(SETTINGS_TARGET) $(SETTINGS_SRCS) $(LDFLAGS)

$(COL_TARGET): $(COL_SRCS)
	$(CC) $(CFLAGS) -o $(COL_TARGET) $(COL_SRCS) $(LDFLAGS)

# #2623: the host headers are generated from assets/manifest.json ALONE, into
# their own directory. No host link set reads a game-derived pixel -- the four
# #2087 link sets reached tex_manifest.h through two includes that used no symbol
# from it (deleted in #2623), and the only reader of g_carray_textures
# (src/graphics.c:726) is not compiled by any host target. The host side needs
# tex_geometry.h (nine suites link src/ui/sidebar.c) plus the one carray whose
# source is ours (test_sidebar_bake includes tex_sidebar_bg.c): one PNG, not the
# 20 derived files or 35 MB of pixels.
#
# NOT build/generated: the root Makefile's full-bake target is
# $(TEX_GEN_DIR)/tex_manifest.c. A partial file written there looks up to date to
# the EBOOT build, which would then link a manifest missing most textures. The
# generator marks headers-only output PARTIAL, and it goes beside that dir.
#
# The tex_geometry.h rule owns the single generator run -- it writes
# tex_manifest.h, tex_geometry.h and the carray together. The other two name it as
# a prerequisite and only re-run if their file was deleted. A multi-target rule
# (`a b: prereqs`) is not enough under -j: make 3.81 runs the recipe once per
# requested target, and #2087 measured three concurrent runs rewriting the headers
# underneath suites that had already compiled. Grouped targets (`&:`) need make
# 4.3, which this repo does not have on macOS.
#
# Both suite edges are real prerequisites, not order-only: a re-bake that changes a
# texture size must rebuild the suites that read the number.
$(SB_TARGET): $(SB_SRCS) $(HOST_GEN)/tex_geometry.h | $(HOST_GEN)/tex_sidebar_bg.c
	$(CC) $(CFLAGS) -o $(SB_TARGET) $(SB_SRCS) $(LDFLAGS)

$(SBD_TARGET): $(SBD_SRCS) $(HOST_GEN)/tex_geometry.h  # #2627
	$(CC) $(CFLAGS) -o $(SBD_TARGET) $(SBD_SRCS) $(LDFLAGS)

tex-manifest: $(HOST_GEN)/tex_manifest.h
tex-geometry: $(HOST_GEN)/tex_geometry.h

# #1247: the sidebar carray is generated, never committed (PSP-47 #1072). #2623:
# it is produced by the same headers-only pass, which bakes this one ours-only
# entry and opens no other PNG, so a clean tree with no game-derived art works.
$(HOST_GEN)/tex_geometry.h: ../../assets/manifest.json ../../tools/build_textures.py ../../tools/texture_quant.py ../../assets/generated/ui/sidebar/sidebar_bg.png
	mkdir -p $(HOST_GEN)
	cd ../.. && python3 tools/build_textures.py --headers-only --only sidebar_bg --outdir build/host-gen/generated

$(HOST_GEN)/tex_manifest.h: $(HOST_GEN)/tex_geometry.h
	@test -f $@ || (mkdir -p $(HOST_GEN) && cd ../.. && python3 tools/build_textures.py --headers-only --only sidebar_bg --outdir build/host-gen/generated)

$(HOST_GEN)/tex_sidebar_bg.c: $(HOST_GEN)/tex_geometry.h
	@test -f $@ || (mkdir -p $(HOST_GEN) && cd ../.. && python3 tools/build_textures.py --headers-only --only sidebar_bg --outdir build/host-gen/generated)

# NOTE for CI: the recipe calls `python3 tools/build_textures.py`, which needs
# Pillow, and several scripts/ checks need Python 3.10+ (`X | None` syntax).
# A runner's default /usr/bin/python3 is 3.9 on some images, which fails both.

$(CHROME_TARGET): $(CHROME_SRCS)
	$(CC) $(CFLAGS) -o $(CHROME_TARGET) $(CHROME_SRCS) $(LDFLAGS)

$(SETS_TARGET): $(SETS_SRCS)
	$(CC) $(CFLAGS) -o $(SETS_TARGET) $(SETS_SRCS) $(LDFLAGS)

$(RSU_TARGET): $(RSU_SRCS)
	$(CC) $(CFLAGS) -o $(RSU_TARGET) $(RSU_SRCS) $(LDFLAGS)

$(CO_TARGET): $(CO_SRCS) $(HOST_GEN)/tex_geometry.h  # #2627
	$(CC) $(CFLAGS) -o $(CO_TARGET) $(CO_SRCS) $(LDFLAGS)

$(RNG_TARGET): $(RNG_SRCS)
	$(CC) $(CFLAGS) -o $(RNG_TARGET) $(RNG_SRCS) $(LDFLAGS)

$(BG_TARGET): $(BG_SRCS)
	$(CC) $(CFLAGS) -o $(BG_TARGET) $(BG_SRCS) $(LDFLAGS) -lm

$(DSBG_TARGET): $(DSBG_SRCS)
	$(CC) $(CFLAGS) -o $(DSBG_TARGET) $(DSBG_SRCS) $(LDFLAGS) -lm

$(DDL_TARGET): $(DDL_SRCS)
	$(CC) $(CFLAGS) -o $(DDL_TARGET) $(DDL_SRCS) $(LDFLAGS)
$(BE2111_TARGET): $(BE2111_SRCS)
	$(CC) $(CFLAGS) -o $(BE2111_TARGET) $(BE2111_SRCS) $(LDFLAGS)


$(SHAKE_TARGET): $(SHAKE_SRCS)
	$(CC) $(CFLAGS) -o $(SHAKE_TARGET) $(SHAKE_SRCS) $(LDFLAGS) -lm

$(DGP_TARGET): $(DGP_SRCS)
	$(CC) $(CFLAGS) -o $(DGP_TARGET) $(DGP_SRCS) $(LDFLAGS) -lm

$(MBUD_TARGET): $(MBUD_SRCS)
	$(CC) $(CFLAGS) -o $(MBUD_TARGET) $(MBUD_SRCS) $(LDFLAGS) -lm

$(GP_TARGET): $(GP_SRCS)
	$(CC) $(CFLAGS) -o $(GP_TARGET) $(GP_SRCS) $(LDFLAGS) -lm

$(UIB_TARGET): $(UIB_SRCS)
	$(CC) $(CFLAGS) -I./stubs -o $(UIB_TARGET) $(UIB_SRCS) $(LDFLAGS) -lm

$(DUI_TARGET): $(DUI_SRCS)
	$(CC) $(CFLAGS) -I./stubs -o $(DUI_TARGET) $(DUI_SRCS) $(LDFLAGS) -lm

# #1964: depends on the header, not just the .c — the label format under test
# lives in src/sfx_emitter.h, and a target that did not name it would not rebuild
# when the shipped format changed.
$(SFEM_TARGET): $(SFEM_SRCS) ../../src/sfx_emitter.h
	$(CC) $(CFLAGS) -o $(SFEM_TARGET) $(SFEM_SRCS) $(LDFLAGS) -lm

$(GFX_TARGET): $(GFX_SRCS)
	$(CC) $(CFLAGS) -o $(GFX_TARGET) $(GFX_SRCS) $(LDFLAGS) -lm

$(LT_TARGET): $(LT_SRCS)
	$(CC) $(CFLAGS) -o $(LT_TARGET) $(LT_SRCS) $(LDFLAGS)

$(SHOPSCR_TARGET): $(SHOPSCR_SRCS) $(HOST_GEN)/tex_geometry.h  # #2627
	$(CC) $(CFLAGS) -o $(SHOPSCR_TARGET) $(SHOPSCR_SRCS) $(LDFLAGS) -lm
$(DWSHOP_TARGET): $(DWSHOP_SRCS)
	$(CC) $(CFLAGS) -o $(DWSHOP_TARGET) $(DWSHOP_SRCS) $(LDFLAGS) -lm

$(MD_TARGET): $(MD_SRCS)
	$(CC) $(CFLAGS) -o $(MD_TARGET) $(MD_SRCS) $(LDFLAGS) -lm

$(SHTREE_TARGET): $(SHTREE_SRCS) $(HOST_GEN)/tex_geometry.h  # #2627
	$(CC) $(CFLAGS) -o $(SHTREE_TARGET) $(SHTREE_SRCS) $(LDFLAGS) -lm

$(SHFOCUS_TARGET): $(SHFOCUS_SRCS)
	$(CC) $(CFLAGS) -o $(SHFOCUS_TARGET) $(SHFOCUS_SRCS) $(LDFLAGS) -lm
$(IG_TARGET): $(IG_SRCS) $(HOST_GEN)/tex_geometry.h  # #2627
	$(CC) $(CFLAGS) -o $(IG_TARGET) $(IG_SRCS) $(LDFLAGS) -lm

$(HLAY_TARGET): $(HLAY_SRCS)
	$(CC) $(CFLAGS) -o $(HLAY_TARGET) $(HLAY_SRCS) $(LDFLAGS) -lm

$(SEQ_TARGET): $(SEQ_SRCS) $(HOST_GEN)/tex_geometry.h  # #2627
	$(CC) $(CFLAGS) -o $(SEQ_TARGET) $(SEQ_SRCS) $(LDFLAGS) -lm

$(IRAIL_TARGET): $(IRAIL_SRCS) $(HOST_GEN)/tex_geometry.h  # #2627
	$(CC) $(CFLAGS) -o $(IRAIL_TARGET) $(IRAIL_SRCS) $(LDFLAGS) -lm
$(TP_TARGET): $(TP_SRCS)
	$(CC) $(CFLAGS) -o $(TP_TARGET) $(TP_SRCS) $(LDFLAGS)
$(IDLE_TARGET): $(IDLE_SRCS)

	$(CC) $(CFLAGS) -o $(IDLE_TARGET) $(IDLE_SRCS) $(LDFLAGS) -lm

$(JUICE_TARGET): $(JUICE_SRCS)
	$(CC) $(CFLAGS) -o $(JUICE_TARGET) $(JUICE_SRCS) $(LDFLAGS)

$(SUSTAIN_TARGET): $(SUSTAIN_SRCS)
	$(CC) $(CFLAGS) -o $(SUSTAIN_TARGET) $(SUSTAIN_SRCS) $(LDFLAGS)

$(CB_TARGET): $(CB_SRCS)
	$(CC) $(CFLAGS) -o $(CB_TARGET) $(CB_SRCS) $(LDFLAGS) -lm

# POOL_SRCS/POOL_TARGET are defined above, next to the other suite vars: they
# MUST precede TEST_TARGETS, because all:'s prerequisite list is expanded when
# the line is parsed (see the note on TEST_TARGETS).

$(DISSOLVE_TARGET): $(DISSOLVE_SRCS)
	$(CC) $(CFLAGS) -o $(DISSOLVE_TARGET) $(DISSOLVE_SRCS) $(LDFLAGS) -lm

$(POP_TARGET): $(POP_SRCS)
	$(CC) $(CFLAGS) -o $(POP_TARGET) $(POP_SRCS) $(LDFLAGS) -lm

$(FLC_TARGET): $(FLC_SRCS)
	$(CC) $(CFLAGS) -o $(FLC_TARGET) $(FLC_SRCS) $(LDFLAGS) -lm

$(HOVER_TARGET): $(HOVER_SRCS)
	$(CC) $(CFLAGS) -o $(HOVER_TARGET) $(HOVER_SRCS) $(LDFLAGS) -lm

$(UND_TARGET): $(UND_SRCS)
	$(CC) $(CFLAGS) -o $(UND_TARGET) $(UND_SRCS) $(LDFLAGS) -lm

$(EAG_TARGET): $(EAG_SRCS)
	$(CC) $(CFLAGS) -o $(EAG_TARGET) $(EAG_SRCS) $(LDFLAGS) -lm

$(SHEEN_TARGET): $(SHEEN_SRCS)
	$(CC) $(CFLAGS) -o $(SHEEN_TARGET) $(SHEEN_SRCS) $(LDFLAGS) -lm

$(SOUL_TARGET): $(SOUL_SRCS)
	$(CC) $(CFLAGS) -o $(SOUL_TARGET) $(SOUL_SRCS) $(LDFLAGS) -lm

$(EXPLODE_TARGET): $(EXPLODE_SRCS)
	$(CC) $(CFLAGS) -o $(EXPLODE_TARGET) $(EXPLODE_SRCS) $(LDFLAGS) -lm

$(SHATTER_TARGET): $(SHATTER_SRCS)
	$(CC) $(CFLAGS) -o $(SHATTER_TARGET) $(SHATTER_SRCS) $(LDFLAGS) -lm

$(EVICT_TARGET): $(EVICT_SRCS)
	$(CC) $(CFLAGS) -o $(EVICT_TARGET) $(EVICT_SRCS) $(LDFLAGS) -lm

$(FLT_TARGET): $(FLT_SRCS)
	$(CC) $(CFLAGS) -o $(FLT_TARGET) $(FLT_SRCS) $(LDFLAGS) -lm

# #1481/#1562: the §5.8 text-effects suite. This rule must exist: the target's
# name alone is not enough — make's built-in `%: %.c` rule would compile
# test_text_effects.c WITHOUT test_stubs.c, and the link then fails on
# `_g_settings` (plus the .inc's own entry points) rather than rebuilding.
$(TEF_TARGET): $(TEF_SRCS)
	$(CC) $(CFLAGS) -o $(TEF_TARGET) $(TEF_SRCS) $(LDFLAGS) -lm

$(PARTICLES_TARGET): $(PARTICLES_SRCS)
	$(CC) $(CFLAGS) -o $(PARTICLES_TARGET) $(PARTICLES_SRCS) $(LDFLAGS) -lm

$(PH_TARGET): $(PH_SRCS)
	$(CC) $(CFLAGS) -o $(PH_TARGET) $(PH_SRCS) $(LDFLAGS) -lm

$(MOVE_TARGET): $(MOVE_SRCS)
	$(CC) $(CFLAGS) -o $(MOVE_TARGET) $(MOVE_SRCS) $(LDFLAGS) -lm

$(BOOST_TARGET): $(BOOST_SRCS)
	$(CC) $(CFLAGS) -o $(BOOST_TARGET) $(BOOST_SRCS) $(LDFLAGS) -lm

$(RSLOT_TARGET): $(RSLOT_SRCS)
	$(CC) $(CFLAGS) -o $(RSLOT_TARGET) $(RSLOT_SRCS) $(LDFLAGS) -lm

$(SW_TARGET): $(SW_SRCS)
	$(CC) $(CFLAGS) -o $(SW_TARGET) $(SW_SRCS) $(LDFLAGS)

$(AR_TARGET): $(AR_SRCS)
	$(CC) $(CFLAGS) -o $(AR_TARGET) $(AR_SRCS) $(LDFLAGS)

$(QT_TARGET): $(QT_SRCS)
	$(CC) $(CFLAGS) -o $(QT_TARGET) $(QT_SRCS) $(LDFLAGS)

$(POOL_TARGET): $(POOL_SRCS)
	$(CC) $(CFLAGS) -o $(POOL_TARGET) $(POOL_SRCS) $(LDFLAGS) -lm

$(TSEAM_TARGET): $(TSEAM_SRCS)
	$(CC) $(CFLAGS) -o $(TSEAM_TARGET) $(TSEAM_SRCS) $(LDFLAGS) -lm

$(ROUTER_TARGET): $(ROUTER_SRCS)
	$(CC) $(CFLAGS) -o $(ROUTER_TARGET) $(ROUTER_SRCS) $(LDFLAGS)

$(ENDLESS_TARGET): $(ENDLESS_SRCS)
	$(CC) $(CFLAGS) -o $(ENDLESS_TARGET) $(ENDLESS_SRCS) $(LDFLAGS) -lm

# Sanitizer findings are recoverable by default — UBSan's halt_on_error defaults to 0 and
# -fno-sanitize-recover is not set — so a suite can print `runtime error:` lines and still
# exit 0. That is how `Unit Tests (Host)` went green with two of them (#1398). The run
# phase therefore scans what each suite printed and fails on any finding no waiver covers.
# A known-benign report is tolerated by adding an explicit pattern (with a reason) to
# ubsan-waivers.txt — never by disabling the class. ASan needs none of this: it aborts.
RUN_LOG_DIR   = ../../build/unit-run-logs
UBSAN_WAIVERS = ubsan-waivers.txt

# #2327: the probe check_sanitizer_lane.sh runs, built by THIS Makefile so it
# carries the same CFLAGS as the suites. A copy of the flags inside the script
# would drift and stop describing what the suites build with — the #2159 shape.
# Not a suite: no *_TARGET/*_SRCS, so check_test_targets.sh leaves it alone, and
# the source is not test_*.c so check_suites_can_fail.sh does not call it vacuous.
SANITIZER_LANE_PROBE = test_sanitizer_lane_probe

sanitizer-lane-probe: $(SANITIZER_LANE_PROBE)

$(SANITIZER_LANE_PROBE): sanitizer_lane_probe.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# Guard the single-source-of-truth list: a *_TARGET defined after `all:` (or not
# defined at all) silently drops its suite from the build or skips it entirely.
# Reads the Makefile, so no parallel name list to drift out of sync — see
# check_test_targets.sh for the full failure modes.
# #2052: regenerate the included TEST_TARGETS list from the suite blocks. Adding a
# suite now means adding its *_SRCS/*_TARGET block and running this — the previous
# arrangement appended to one of two shared TEST_TARGETS lines, which collided five
# PRs in one day. Wired into check-test-targets so a stale list is caught rather than
# silently dropping the suite it omits.
targets:
	@bash ./gen_targets_mk.sh Makefile targets.mk

check-test-targets: targets
	@bash ./check_test_targets.sh Makefile

# Unity-build fidelity: every src/*.c a suite links must be in the unity include
# graph, so tests never ship orphan code (#2325).
check-unity-build-fidelity:
	@python3 ../../scripts/check-unity-build-fidelity.py

# #2317: a host suite may not restate a production function. A suite that asserts
# against a copy cannot fail when the real code changes — the R-4 cluster's whole
# mechanism. The real tree is checked first, then the checker's own fixtures are
# driven (a seeded duplicate must fail, a clean tree must pass), so the gate is
# proved to bite rather than merely present. This is the behavioural counterpart
# to check-test-reachability.py, which sees only whether a module can be linked.
check-test-shadow-duplication:
	@python3 ../../scripts/check-test-shadow-duplication.py
	@python3 ../../scripts/check-test-shadow-duplication.py --selftest


# Proves the documentation-corpus gate still bites (#1561): reachable, marked,
# linked, stamped — each rule driven to failure against a fixture corpus, plus
# the missing-entry-point case failing closed rather than passing quietly.
check-doc-index-selftest:
	@bash ./check_doc_index_selftest.sh

# #2254: doc-status --check verified consistency but not freshness, so a stale
# stamp passed. This drives the shipped checker against a fixture repo: a stale
# stamp fails with bound+distance+remedy, the 120/121 boundary holds, and the
# old build-number rule still bites.
check-doc-status-selftest:
	@bash ./check_doc_status_selftest.sh

# #2123: a roadmap must not state a closed-count its own story table (or the
# other roadmap's table) contradicts. v1.6 claimed v1.5 "closed 35/35" over a
# 34-row table, and STATUS.md cited the pair as evidence of completeness.
check-roadmap-counts: | check-roadmap-counts-selftest
	@python3 ../../scripts/check_roadmap_closed_counts.py

check-roadmap-counts-selftest:
	@python3 ./check_roadmap_counts_selftest.py

# "No CI run at all" must read differently from "a red run" (#1966): a push
# produced total_count 0 with no run object, which the PR checks UI cannot
# distinguish from a pending check. Five verdicts driven against a stub gh, so
# the classification cannot collapse into a shrug.
check-ci-runs-selftest:
	@bash ./check_ci_runs_selftest.sh

# Keeps the pre-commit hook cheap and the pre-merge gate honest (#1298), and the
# pre-push lane seconds-scale (#1639).
check-hook-fast-lane:
	@bash ./check_hook_fast_lane.sh

# One agent, two proposals, one prompt: the double-dispatch that orphaned #1966
# and then #1979 on 2026-10-01. The second prompt REDIRECTS the turn in flight
# rather than queueing, so the earlier issue is left leased with nothing running
# on it -- and nothing in the dispatcher reports a failure. Fails against a
# dispatch.py whose per-proposal status re-read is removed.
check-dispatch-no-double-prompt:
	@python3 ./dispatch_double_dispatch_control.py

# #1980: an issue with an open PR is a hard skip that PRINTS its reason and stays
# claimable by hand. Lease state alone cannot see this: the agent that delivered
# the PR has released its lease, so the issue reads as free and gets re-paired --
# which sent #1829 and #1964 to two agents while PR #1972 was open against both.
# Fails against a dispatch.py that does not skip, AND against one that skips
# silently, because a skip with no reason line is indistinguishable from a filter
# that matched nothing.
check-dispatch-open-pr-guard:
	@python3 ./dispatch_open_pr_control.py

# #2076: the dispatch controls must stay hermetic -- no live gh/herdr, and no
# dependency on which issues happen to be open. Reported as a live-issue
# coupling that does not exist; the guard holds the property that was mistaken
# for the fault, so the two are not confused again.
check-dispatch-controls-hermetic:
	@python3 ./check_dispatch_controls_hermetic.py

# #2095: classify the branches that hold commits on no remote, separating
# squash-merged (LANDED, a false positive of the raw count) from genuinely
# unlanded (AT RISK). The control builds its own fixtures, so it does not depend
# on which branches happen to exist in the checkout running it.
check-branch-reclamation:
	@python3 ./branch_reclamation_control.py

# #2094: an orphaned stash -- one whose worktree no longer exists -- is durable
# and invisible to every other sweep, so the control owns its own fixture repo and
# reads no live worktree, stash or agent. Both directions matter: a live stash
# reported as an orphan is noise, a real one missed is the #2094 defect.
check-orphan-stashes:
	@python3 ./check_orphan_stashes_control.py

# #1990: the lease must refuse an issue whose fix is already on the mainline,
# and must still grant one for genuinely open work. Both directions are asserted
# — a one-directional test passes just as well against a gate that refuses
# everything, so only holding both at once says the gate discriminates.
check-lease-reachability:
	@python3 ./lease_reachability_control.py

# A turn that ends is not a delivery (#2002). Two agents finished verified work
# on 2026-10-01 and left it where one `git gc` from gone: three #1495 commits
# unpushed on no remote, nine uncommitted #1479 files in a pool worktree.
# Neither had a PR, and the dispatcher had reported success for both.
#
# The settle check compares remote refs captured BEFORE the prompt against the
# refs now, and fails closed: an unreadable agent status or an unreadable remote
# is UNSETTLED, never a false all-clear. Fails against a dispatch.py whose
# settle check is removed.
check-dispatch-settle:
	@python3 ./dispatch_settle_control.py

check-dispatch-already-landed:
	@python3 ./dispatch_already_landed_control.py

# #2093: a turn killed by a provider refusal reads as `idle`, because herdr's
# whole vocabulary is {done, idle, working} -- measured on 13 live agents, with
# no blocked/error state to use instead. So the settle check told the operator to
# "ask it to push and open a PR" about a turn that died before writing anything:
# advice that cannot be followed, on #2062. This control asserts the refusal is
# its own verdict and that the impossible advice is suppressed. Fails against a
# dispatch.py whose detector is folded back into idle.
check-dispatch-refusal:
	@python3 ./dispatch_refusal_control.py

# #2157: `--execute` printed `done` when it dispatched nothing and exited 1 --
# a success word over a no-op. The dry-run already printed the honest
# `unassigned:` block; the execute path computed the same reasons and threw
# them away. This control drives the real propose() -> execute() -> main()
# path against a synthetic fleet and pins BOTH directions: a fully blocked
# fleet prints NOTHING (not `done`) and exits non-zero, and one safe pair
# prints `done`, prompts the agent, and exits 0. Fails against a dispatch.py
# whose execute path prints `done` unconditionally.
check-dispatch-execute-honest:
	@python3 ./dispatch_execute_honest_control.py

# #2000: the nested-worktree skip conflated two situations that need different
# remedies. An agent whose recorded cwd is GONE is told to "re-home before
# dispatch" — but nothing in the tree can restore a deleted directory, so the
# line sends the operator hunting something already gone. The control asserts
# BOTH states still hard-skip (the guard is not weakened) while only the
# reported reason differs. Fails against a dispatch.py without the split.
check-dispatch-nested-cwd:
	@python3 ./dispatch_nested_cwd_control.py

# #2156: is_nested_cwd decides which agents the dispatcher may hand work to.
# #2133 fixed the predicate; nothing asserted it directly, and the only TRUE
# shape -- a worktree nested inside another -- was built by no control at all,
# so an always-False predicate passed everything.
check-dispatch-is-nested-cwd:
	@python3 ./dispatch_is_nested_cwd_control.py

# #2174: `propose()` held an agent out of all new work when its branch had
# commits github/main lacks, and never asked whether a merged PR had already
# delivered them -- so an agent whose work WAS merged was excluded forever,
# permanently, while the queue sat undispatched (measured 2026-10-05: 9 of 10
# agents idle, 13 issues free, "no dispatch proposed").
#
# Separate from check_dispatch_worktree.py on purpose: that suite proves
# delivered_by_mainline() ANSWERS correctly, this proves the DISPATCHER USES the
# answer. Both directions, because a one-sided control passes just as well
# against a gate that frees everyone: the merged agent must be PAIRED with an
# issue, and the genuinely-unmerged one must be held with a reason.
check-dispatch-merged-branch:
	@python3 ./dispatch_merged_branch_control.py

check-dispatch-worktree:
	@python3 ./check_dispatch_worktree.py

# #2159: no rule may serve more than one target, and each check-* must run the
# script it names. Resolved by keeping BOTH sides: #2159's guard and #2156's
# control are independent additions to the same part of the file.
check-gate-wiring:
	@bash ./check_gate_wiring.sh

# #2373 (child of spec #2372): re-pairing an issue to the same live agent
# identity that holds its lease renews instead of re-claiming, so long waves
# stop expiring mid-flight -- and a renewal failure is loud, never silent.
# Fails against a dispatch.py that always claims (holder re-pairs expire) AND
# against one that renews unconditionally (a stranger's live lease gets taken).
check-dispatch-renew:
	@python3 ./dispatch_renew_control.py

# #2112: the `busy_dirs` write-only claim. Separate from the nested-cwd control
# because that one drives agents(); this one drives propose(), which is the only
# place busy_dirs is read.
#
# #2159: these three were ONE rule with three targets (and check-assets-dimensions
# named twice). In make that is a single recipe serving all of them, so
# `make check-assets-dimensions` ran the dispatch control, printed PASS, and
# exited 0 without ever invoking check_assets_dimensions.sh — which nothing in
# the tree invoked at all. The union came from two sibling rebases (#2142's and
# #2140's) each rewriting this line as "union the .PHONY/run targets". One rule
# per target, each naming the script it is supposed to run.
check-dispatch-conflict-dirs:
	@python3 ./dispatch_conflict_dirs_control.py

# #2142: oversized textures are silently dropped by the PSP toolchain, so a
# legal-looking asset can ship unpacked.
check-assets-dimensions:
	@bash ./check_assets_dimensions.sh

# #2140: EBOOT.PBP consumed the icon and splash PNGs but declared no dependency
# on them (PSPSDK build.mak:209), so a re-skin rebuilt to a byte-identical EBOOT.
check-eboot-media-deps: | check-eboot-media-deps-selftest
	@bash ./check_eboot_media_deps_selftest.sh

check-eboot-media-deps-selftest:
	@bash ./check_eboot_media_deps_selftest.sh

# #1639: the pre-push gate driven as real pushes in a throwaway repository — the
# lost INDEX row refused with both counts named, the non-feature ref skip, the loud
# escape, and the hook's cost measured rather than asserted.
check-pre-push-hook:
	@bash ./check_pre_push_hook.sh

# Proves check_test_targets.sh still bites in both directions (#1550) — a guard that has
# only ever passed is not evidence, and its first cut could not see an unwired suite.
check-test-targets-selftest:
	@bash ./check_test_targets_selftest.sh

# #2446: check_test_targets.sh reads THIS Makefile in isolation, so a stale branch that
# squash-merges replaces it with the version from its cut time and orphans every suite
# merged since — the *_TARGET and *_SRCS block vanish, nothing references them, and the
# ordering guard sees a self-consistent file and passes. This compares against the
# integration line instead: every *_TARGET defined there must still be defined here.
check-suite-erosion:
	@bash ./check_suite_erosion.sh

# #2129: a suite that cannot exit non-zero reports PASS on rc 0 alone. The one
# this found — test_ui_card printed 21 PASS lines and asserted nothing, so
# deleting the whole body of ui_draw_card() left it green.
check-suites-can-fail:
	@bash ./check_suites_can_fail.sh

# …and the guard above has to keep biting in both directions, or it is a comment
# with an exit code. Two of its own rules were wrong on first run (see the
# selftest's header), which is the argument for proving it against fixtures.
check-suites-can-fail-selftest:
	@bash ./check_suites_can_fail_selftest.sh

# #2327: a sanitizer flag that is not actually catching is decoration. This runs a
# probe built with the suites' own CFLAGS and requires a diagnostic back — so the
# Linux lane (address,undefined) and the Darwin lane (undefined; ASan cannot start
# on macOS) are both judged, and turning the flag off fails the run.
check-sanitizer-lane:
	@bash ./check_sanitizer_lane.sh

# …and the probe has to stay discriminating: silent without the sanitizer, loud
# with it, or check-sanitizer-lane is a green light wired to nothing.
check-sanitizer-lane-selftest:
	@bash ./check_sanitizer_lane_selftest.sh

# #2418: the check-* phase now runs in a bounded pool (run_check_phase.sh), so the
# pool's own two properties — the phase's output is replayed in the order given,
# and a failing check fails the phase — are proved against a throwaway Makefile
# rather than assumed from a green tree (whose checks all pass and may finish in
# order anyway).
check-check-phase-pool-selftest:
	@bash ./check_check_phase_pool_selftest.sh

# Every build surface CI compiles must be reachable locally (#1300) — a surface only
# CI can build is a surface no local run can fail on. See check_ci_local_parity.sh.
check-ci-parity:
	@bash ./check_ci_local_parity.sh

# A merge commit must not be judged as having added the mainline's records (#1432).
# The gate's merge path is exercised only here (#1441) — throwaway repos, real
# invocations, both directions: the merge passes and the branch-local rules bite.
check-chg-record-merge:
	@bash ./check_chg_record_merge.sh

# The scaffold's own output must pass the record gate (#1947): chg-new.sh used to
# consume the frontmatter's opening fence, so every record needed hand-repair the
# gate could not see was repaired. Throwaway repos, real scaffold, real gate, and
# the pre-fix sed driven back in to prove the assertions bite.
check-chg-scaffold-selftest:
	@bash ./check_chg_scaffold_selftest.sh

# #2018/#2411: a change record's REQUIRED SECTIONS must hold real content. The two
# pre-existing rules are token checks, so they cannot see a scaffold whose H1 and
# bullets were rewritten. Cases 1/2/3/5/6 all PASS the pre-fix gate (db738a09) and
# fail this one — the teeth are proved, not asserted. Case 7 compares the live SET
# of empty required sections on main against the committed, shrink-only baseline
# tests/unit/chg-empty-sections-baseline.txt (the same membership model as
# reachability/citation): a new empty section fails, a filled one leaves a stale
# row that also fails. The previous scalar count (#2411) failed in BOTH directions
# and had to be hand-edited on unrelated waves; the SET names the row instead.
check-chg-section-selftest:
	@bash ./check_chg_section_selftest.sh

# #2411: the named one-command refresh for the empty-section baseline above. Runs
# ONLY the sweep + write (the selftest's --update fast path), never the throwaway-
# repo cases. Refreshing is a deliberate act — the failure messages point here so a
# reader who has genuinely filled a record, or intentionally shipped one empty, has
# one obvious command rather than a hand edit.
check-chg-section-selftest-update:
	@bash ./check_chg_section_selftest.sh --update

# A short mainline name must never be handed to git: a local branch called github/main wins
# over refs/remotes/github/main, and the gates then judge a stale tree (#1470).
check-mainline-ref:
	@bash ./check_mainline_ref.sh

# #2462: the line, the clean predicate and the verdict have ONE owner. Every case drives
# the shipped script through its command-line surface; each pair's control (the same
# fixture with the shadow removed / a tracked edit / a finding instead of an audit
# failure) keeps the rule load-bearing. Includes the two live #1470 defects — the golden
# tier and the reclamation sweep both used to hand git a short ref name.
check-check-family:
	@bash ./check_check_family.sh

# A checkout whose local `main` is another line answers `git show main:` about that line, and a
# *missing* integration ref must not read as a diverged one (#1559). Fixture repos only — the
# host checkout is deliberately never judged here, because in the board's default checkout the
# local main genuinely is a kanban-merge line and a self-test that judged it would be red for
# every worker. The checkout itself is judged by `scripts/check-mainline-checkout.sh`.
check-mainline-checkout:
	@bash ./check_mainline_checkout.sh

# #19: a detached HEAD has no branch to hold uncommitted work, so `git checkout .` takes
# the edits with it — the state four tickets worked in, where six files ended up existing
# nowhere but the working tree. The guard fires only on the two together (detached AND a
# dirty tracked tree): detached-and-clean and dirty-on-a-branch are both normal. The
# untracked-only case is the control that keeps "tracked" load-bearing.
check-detached-head-work:
	@bash ./check_detached_head_work.sh

# #2487: the volume reached 100% mid-run and two agents died — one after a `wip:`
# commit, one with uncommitted edits and no commit at all. The guard is only worth
# having if it BITES, so this drives the real script under a stubbed threshold in both
# directions: it must refuse far above the volume and pass at 1 MB. Without the second
# control, "always refuses" would pass just as well.
check-free-space:
	@bash ./check_free_space.sh

# #2490: the guard is only worth having if it BITES. This drives a fixture repo through
# both arms — unset and shadowed must warn, the repo value must pass in either spelling —
# and checks the warning names both values and the installer, that no config is changed,
# and that the gate reads a shadow as findings rather than could-not-audit.
check-hooks-path:
	@bash ./check_hooks_path.sh

# #2513: a geometry record is only worth having if it BITES. This drives the checker from
# both sides — a record that agrees with its PNG, one that does not (naming both numbers),
# an absent size, and an unreadable manifest — and then checks the repo's own entries.
check-asset-geometry:
	@bash ./check_asset_geometry.sh

# #2522: the gate's summary is only useful if it renders every state distinctly and prints
# last. This drives the formatter with each state — ok, findings, could-not-audit, skipped —
# and checks the gate records at pass()/fail() and prints before its exit.
check-gate-summary:
	@bash ./check_gate_summary.sh

# #2488: a push helper that trusts `git push`'s own output reproduces the bug it exists
# to prevent, one layer up. This drives a real bare repo through both arms — a push that
# moves the ref and a push that is refused — and requires the second to report the OLD ref.
check-verified-push:
	@bash ./check_verified_push.sh

# The main.c gate must pass for a commit that deliberately carries the change,
# and fail for a change the commit does not carry — a gate whose only pass is
# --no-verify teaches the bypass it exists to prevent (#1439).
check-main-c-protection:
	@bash ./check_main_c_protection.sh

# The golden fixture is generated under tests/, inside the style pathspec, and
# the writer's own serialisation is not clang-format's JSON style — so a capture
# used to leave the tree dirty against the style check (#1440).
check-golden-json-style:
	@bash ./check_golden_json_style.sh

# #1840: the sidebar draw must stay hoisted above game_draw_shop()'s substage
# switch. No host suite can drive that draw (it needs GPU symbols), so nothing
# else in `make test` would notice the sidebar going missing on a pack screen
# again — the #1832 bug was live with the whole suite green.
check-shop-sidebar-hoist:
	@bash ./check_shop_sidebar_hoist.sh

# #2222: check-doc-index rule 6 only asserts a cited line falls INSIDE the file, so
# draw_card() at src/card_render.c:59 passed while the function lives at :234. This
# gate asks the stronger question — is the named symbol on the cited line — and
# enforces it against tests/unit/citation-drift-baseline.txt. A NEW drift fails; a
# baseline line naming a citation that has since been fixed also fails, because the
# baseline should shrink. Fixing a drift means deleting its line, not adding one.
check-citation-freshness:
	@bash ./check_citation_freshness.sh

# #2113: the animation-coverage doc's prose verdict and its own §2 table disagreed
# for months (prose said 33/29/5, the table parsed to 37/29/7/1), and STATUS.md
# restated the prose's numbers — so the page a reader opens first under-reported
# the shortfall. The figures are therefore DERIVED from the table and asserted
# against both documents, so a row added to the table cannot leave the prose
# behind. Verified failing on the exact drift that was live.
check-anim-coverage-verdict:
	@bash ./check_anim_coverage_verdict.sh

# #1454: Git-ref issue leases — concurrent race, TTL expiry, lifecycle
check-issue-lease:
	@bash ./test_issue_lease.sh

# #1937: the lease *reader* in scripts/dispatch.py. test_issue_lease.sh above
# covers the writer and passed throughout while the reader accepted the wrong
# message prefix — so every lease parsed as absent and every claim ref read as
# live forever, jamming the issue pool. The two halves disagreed and only a
# disagreement could show it.
check-dispatch-leases:
	@python3 ./check_dispatch_leases.py

# #1576: the issue importer can start work on a live board — `--park` schedules each
# created row and then verifies it against the board DB, so a park the board ignores
# is a loud failure rather than a spawned worker. The suite stubs gh+hermes and proves
# the verification bites (a board that drops the schedule must fail the run).
check-import-park:
	@bash ./check_import_park.sh

# Real checker in scratch repos: errors fail closed and HEAD is independently checked.
check-conflict-markers:
	@bash ./check_conflict_markers.sh

# The drift classifier tells shifted pins apart from new defects (#2386): every
# verdict driven against synthetic fixtures, never the real baseline.
check-cppcheck-baseline-classify:
	@bash ./check_cppcheck_baseline_classify.sh

# branch-is-docs-only proves its three verdicts in throwaway repos, never the
# real tree: docs-only reads 0, code diff and untracked scratch read 1,
# unresolvable baseline reads 2 (fail-closed, callers run the full audit).
check-branch-docs-only-selftest:
	@bash ./check_branch_docs_only_selftest.sh

# The golden fixtures must be self-consistent, because CI cannot compare the
# frames themselves (the game needs the licensed archive to boot, so the
# workflow's golden step SKIPs and nothing checks a committed pixel) — #1511.
#
# --merge-candidate is passed so a golden re-recorded on this branch is accepted
# (#1912): its anchor names a commit that reaches the integration line only after
# the merge, so without it `make test` is red for a correct change. It defaults to
# HEAD and is overridable, so a caller can name the commit under test explicitly.
check-golden-fixtures:
	@python3 ./check_golden_fixtures.py \
	  --merge-candidate "$(or $(MERGE_CANDIDATE),HEAD)"

# #1534: the settings golden was 49% wrong for forty commits and nothing tripped,
# because the only pixel verdict needs a runtime and nothing tracked the anchors.
# This proves the runtime-free half can fail — and that it passes a sound record.
check-golden-fixtures-selftest:
	@bash ./check_golden_fixtures_selftest.sh

# #2258: the golden harness exported a relative HOME and nothing in tests/unit/
# drove its arg path, so a revert would pass silently. This drives the shipped
# harness with a relative --home (no emulator) and asserts the export is
# absolute and hermetic — plus the reverted shape fails it, so it bites.
check-golden-home-selftest:
	@bash ./check_golden_home_selftest.sh

# #2480: the merge gate now runs the pixel comparison (scoped) plus the stale-anchor
# report. This proves all four outcomes can be produced — ok, findings, stale,
# could-not-audit — and that a mismatch on a stale anchor (re-record) is named
# differently from one on a clean anchor (investigate). Synthetic repos and a stub
# golden-fast: no emulator and no licensed runtime.
check-golden-gate-selftest:
	@bash ./check_golden_gate_selftest.sh

# #2253: check-unmerged-branches counted branches, not work — every unmerged
# branch read as a finding even when its patches had landed. This drives the
# shipped gate against a fixture remote: the squash shape reads landed-noise,
# genuinely new work is a finding, merged is silent, and the finding-free tree
# exits 0.
check-unmerged-branches-selftest:
	@bash ./check_unmerged_branches_selftest.sh

# #2452: a branch may be deleted only if no docs/ citation names it and no commit it
# holds is cited by sha with the proposed delete set as its last ref. A guard whose
# only evidence is "it passes on main" is not proven — this drives the shipped script
# against a fixture repo in both directions, and proves the SET is judged as a set.
check-citation-guard:
	@bash ./check_citation_guard.sh

# #2017: this target RUNS every suite in $(TEST_TARGETS), so it must depend on the
# suites existing. It did not: in `run:` it is prereq 4 while `all` is prereq 26, and
# make builds prereqs in order — so from a pristine checkout it ran 90 suites that had
# not been built, found every one missing, and failed with "90 suite(s) unbuilt". The
# double TEST_TARGETS assignment (#1501/#2009) is real but harmless: make's last
# assignment wins and both are complete, so it was a red herring.
#
# One prerequisite fixes it: on a clean worktree of github/main, `make test` goes
# rc=2 (90 harness errors) -> rc=0 (0 harness errors).
#
# #2317: RUNORDER=reverse runs the same suites in the opposite order. The build
# and the unbuilt-suite check are order-independent; only the execution loop
# reverses. A verdict that depends on cross-suite state — the #2302
# pool-resurrection aliasing was exactly this — then shows up as a run-vs-reverse
# disagreement instead of hiding behind a fixed order. The suite list itself is
# unchanged: `make -C tests/unit run` and `make -C tests/unit run RUNORDER=reverse`
# must report the same pass/fail.
check-color-constants: all
	@bash check_color_constants.sh
	@bash check_color_constants.sh --selftest

	@echo "Running all tests..."
	@missing=0; \
	for t in $(TEST_TARGETS); do \
	if [ ! -x "./$$t" ]; then \
	echo "HARNESS ERROR: $$t is in TEST_TARGETS but was not built by all:"; \
	echo "  -> its *_TARGET var is probably defined AFTER the TEST_TARGETS list"; \
	missing=$$((missing+1)); \
	fi; \
	done; \
	if [ $$missing -gt 0 ]; then echo "$$missing suite(s) unbuilt - aborting"; exit 1; fi
	@targets="$(TEST_TARGETS)"; \
	if [ "$(RUNORDER)" = "reverse" ]; then \
	  targets=$$(printf '%s\n' $$targets | awk '{a[NR]=$$0} END{for(i=NR;i>=1;i--) printf "%s ", a[i]}'); \
	fi; \
	fails=0; \
	findings=0; \
	mkdir -p $(RUN_LOG_DIR); \
	if [ -f $(UBSAN_WAIVERS) ]; then \
	  grep -vE '^[[:space:]]*(#|$$)' $(UBSAN_WAIVERS) > $(RUN_LOG_DIR)/waivers.pat 2>/dev/null || :; \
	else \
	  : > $(RUN_LOG_DIR)/waivers.pat; \
	fi; \
	: > $(RUN_LOG_DIR)/unwaived.txt; \
	for t in $$targets; do \
	  echo "=== $$t ==="; \
	  ./$$t > $(RUN_LOG_DIR)/$$t.log 2>&1; rc=$$?; \
	  cat $(RUN_LOG_DIR)/$$t.log; \
	  if [ $$rc -eq 0 ]; then echo "PASS"; else echo "FAIL"; fails=$$((fails + 1)); fi; \
	  hit=$$(grep -E 'runtime error:' $(RUN_LOG_DIR)/$$t.log 2>/dev/null | grep -vcEf $(RUN_LOG_DIR)/waivers.pat); \
	  if [ $$hit -gt 0 ]; then \
	    echo "  ↳ $$hit unwaived runtime error(s) in $$t"; \
	    grep -E 'runtime error:' $(RUN_LOG_DIR)/$$t.log | grep -vEf $(RUN_LOG_DIR)/waivers.pat | sed "s|^|    |" >> $(RUN_LOG_DIR)/unwaived.txt; \
	    findings=$$((findings + hit)); \
	  fi; \
	done; \
	if [ $$findings -gt 0 ]; then \
	  echo ""; \
	  echo "❌ FAILED: $$findings sanitizer finding(s) that no waiver covers — the suite exit codes hid them:"; \
	  cat $(RUN_LOG_DIR)/unwaived.txt; \
	  echo "   Fix the finding, or add an explicit pattern (with a reason) to $(UBSAN_WAIVERS)."; \
	fi; \
	if [ $$fails -gt 0 ]; then echo "FAILED: $$fails suite(s)"; exit 1; fi; \
	if [ $$findings -gt 0 ]; then echo "FAILED: $$findings unwaived sanitizer finding(s)"; exit 1; fi; \
	echo "All suites passed"

test: run

clean:
	rm -f $(TEST_TARGETS) $(SANITIZER_LANE_PROBE)

# #2141: a deleted manifest source must FAIL the build rather than silently
# reusing the previous carray. The defect was in the build graph (a `find`-based
# prerequisite list), so this runs the real rule against a scratch export and
# asserts on the exit code -- not on the presence of any particular text.
check-asset-source-prereq:
	@python3 ./check_asset_source_prereq.py


# #2479: .PHONY is DERIVED, not appended to. Every `check-*` target — in this file,
# or in the checks/*.mk fragments included below — declares itself with its own rule;
# a second hand-typed copy of the names is duplication that can only drift — and two
# lanes adding a check each appended to this one line, so the merge conflicted even
# when their work was unrelated (GitHub's merge commit does not apply the local
# `.gitattributes` driver, so the union escape could not help either). The only
# hand-written names left are the targets that are not `check-*`; a new `check-*`
# needs no edit here at all.
#
# `gen_check_targets.sh` reads this Makefile and the fragment directory and prints
# the names. It also owns the pool's exclusion list (with each exclusion's reason),
# so "why is this check not run by `run`?" has exactly one place to be answered.
.PHONY: all run test clean test_draw_shop $(SFEM_TARGET) $(shell bash ./gen_check_targets.sh --phony)
# #2418: the check-* prerequisites of `run` used to run one at a time (~5.5 min
# on an 8-core host — the dominant cost of `run`). They now run in a bounded
# worker pool: `check-phase` runs run_check_phase.sh over CHECK_TARGETS, and
# replays each check's captured output in the order below, so the phase reads
# exactly as the serial prerequisite order did. The pool changes only the wall
# clock. Two of the old prerequisites are deliberately absent:
#
#   - check-color-constants is the SUITE runner, not a check; it stays a
#     prerequisite of `run` in its own right.
#   - check-roadmap-counts-selftest and check-eboot-media-deps-selftest are
#     order-only prerequisites of check-roadmap-counts / check-eboot-media-deps.
#     make runs each once inside its parent's nested make; listing them here as
#     well would execute them twice (once standalone, once as the parent's
#     prerequisite) and duplicate their output.
#
# Width is min(available CPUs, PSP_LATRO_CHECK_JOBS_CAP=8). PSP_LATRO_CHECK_JOBS=<n>
# overrides it, and PSP_LATRO_CHECK_JOBS=1 forces the serial loop.
#
# #2479: the list itself is DERIVED from the `check-*` rules in this file and its
# checks/*.mk fragments, so no branch appends to it. The three kinds of deliberate absence (#2418's two, plus
# the refresh/scaffold/peripheral checks) are the exclusion list in
# gen_check_targets.sh, each with its reason beside it — not a second copy here
# that would have to be kept in step. Order is alphabetical, so the pool's replay
# order is a function of the set, not of who appended last.
CHECK_TARGETS := $(shell bash ./gen_check_targets.sh --phase)

# #2479: a NEW check is a file, not a paragraph appended to this one. The recipes
# above are the historical checks (each in its own region, so an edit to one is a
# local change); a check added from now on goes in tests/unit/checks/<name>.mk and
# is included here, so two lanes adding a check add two files and merge without a
# conflict — the Makefile itself is not touched by either. The same directory is
# what gen_check_targets.sh derives .PHONY / CHECK_TARGETS from, so a new check
# needs no list edit anywhere.
#
# The include is sorted and the directory is allowed to be empty (make treats an
# empty include list as nothing), so a checkout without a fragment is normal.
CHECKS_DIR := checks
include $(sort $(wildcard $(CHECKS_DIR)/*.mk))

# #2617: PUBLIC_CI=1 is the public-CI mode, and it is NOT the local default. A public
# tree ships the map and not the frames, so its pool excludes one frame-only check and
# would exit 3 — a red fork PR for a tree shape the contributor did not choose. The mode
# names that exclusion ('Pixels: NOT RECORDED …') and exits 0 for the host outcome, while
# a failed check (a broken map, a stale anchor, bad style) still exits 1. Locally, with a
# licensed copy, leave it unset and keep the honest exit 3.
PUBLIC_CI ?= 0

check-phase:
	@test -n "$(CHECK_TARGETS)" || { echo "check-phase: FATAL: CHECK_TARGETS is empty — gen_check_targets.sh failed; run it by hand to see why"; exit 2; }
	@bash ./run_check_phase.sh $(if $(filter 1,$(PUBLIC_CI)),--public-ci) $(CHECK_TARGETS)

run: all check-phase check-color-constants
