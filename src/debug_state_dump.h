// Debug state dump — extracts game_dump_state() from game_state.c
#pragma once

// stage_name is used by both game_state.c and debug_state_dump.c
const char *stage_name(enum GameStage stage);

#ifdef DEBUG
void game_dump_state(void);
#else
#define game_dump_state() ((void)0)
#endif
