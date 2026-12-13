/* test_run_setup_stubs.c — link stubs for the #1515 host repro.
 *
 * These satisfy the linker for symbols that live in the graphics stack, which the repro never
 * reaches: it calls ui_build_run_setup() and ui_layout() and draws nothing.
 *
 * First version of this file got ui_create_subpage_back_button wrong — declared as returning void,
 * so the caller's `back->focus_order` dereferenced garbage and the repro reported a segfault that
 * belonged to the stub rather than to the code under test. It needs the real return type and a node
 * that survives the build's unguarded dereference at ui_run_setup.c:811.
 */
#include "global.h"
#include "ui.h"

struct Font g_fonts[5];
struct TexCoords g_chips_tex_coords[8];
struct TexCoords g_deck_tex_coords[15];

struct UINode *ui_create_subpage_back_button(int userdata) {
    static struct UINode node; /* zeroed; the repro never draws it */
    (void)userdata;
    return &node;
}

/* #2770: the Continue tab peeks the save for display. This suite has no save
 * layer (and no run to continue), so the peek reports "no save" — which is the
 * branch the tab test asserts. #2800: the count pins that the screen reads it
 * once per entry rather than once per frame. */
int test_peek_calls;
bool game_peek_save_run(struct SaveData *out) {
    (void)out;
    test_peek_calls++;
    return false;
}
