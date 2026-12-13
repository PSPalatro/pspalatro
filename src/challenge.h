#pragma once

// Challenge API — declarations for challenge.c
// (moved out of save.h; game_is_challenge_unlocked / challenge_has_rule are
// currently uncalled but kept for API completeness)

bool game_is_challenge_unlocked(int idx);
bool challenge_has_rule(int rule_id);
