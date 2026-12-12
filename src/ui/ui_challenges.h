#pragma once

void ui_challenges_draw(void);

// Per-frame content reconcile for the challenges list (src/ui/ui_challenges.c).
// The d-pad handler moves the legacy highlight index; this moves the tree's
// focus to match, so the focused row carries the standard button's focus halo.
// Called from ui_screen.c's reconcile_screen() in the update phase (#2454).
// Declared here so the router and host tests can reach it without a local
// extern: #2098 found it reachable only by re-declaring it, which means nothing
// in the tree type-checks against its signature.
void ui_update_challenges(void);
