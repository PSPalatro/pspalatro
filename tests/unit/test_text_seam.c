/* test_text_seam.c — #2422: the node text seam.
 *
 * WHAT THIS PINS
 *
 * Node text has ONE owner: ui_text_set() (src/ui/ui.c, declared in
 * src/ui/ui_text.h). It owns three things callers must not know:
 *
 *   1. the bounded copy — text lands in the node's own storage, never a
 *      caller's buffer, and never past the capacity the seam reports
 *      (ui_text_capacity());
 *   2. the ref-buffer alias rule — assigning a node's own text back to it is a
 *      re-point, not a self-copy (the ref-based refill path);
 *   3. truncation reporting — an over-long string is cut to capacity - 1 and
 *      counted (ui_text_truncations()).
 *
 * SEAMS UNDER TEST (and what each misses)
 *
 *   ui_text_set(n, s)      assign, then read what a reader sees (node->text):
 *                          content, bound, ownership. Misses the LOG_WARN text
 *                          (logs are not captured here) and the byte layout of
 *                          the storage.
 *   ui_text_capacity()     the bound, read from the seam rather than the macro,
 *                          so a capacity change moves code and expectation
 *                          together. Says nothing about content.
 *   ui_text_truncations()  the truncation signal, as a delta. Misses *which*
 *                          node warned once (that dedupe is by name pointer).
 *
 * Everything is observed through the seam: this file never names text_buf, so a
 * refactor that moves the storage stays invisible here unless behaviour moves
 * with it. The source clobber is the ownership probe — the thing a borrowed
 * pointer would fail. The alias case drives the ref-refill path, where the
 * node's own buffer is the source.
 *
 * Compile with:  make test_text_seam && ./test_text_seam
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "global.h"
#include "ui/ui_text.h"

int main(void) {
    printf("── node text seam (#2422) ──\n");

    memset(&g_game_state, 0, sizeof(g_game_state));
    ui_pool_init();

    /* (a) assignment is node-owned: a clobbered source cannot reach the node,
     * and two nodes fed from one source never alias each other. */
    {
        struct UINode *a = ui_label("", 0, 1.0f);
        struct UINode *b = ui_label("", 0, 1.0f);
        assert(a && b);

        char transient[32];
        strcpy(transient, "transient-7");
        ui_text_set(a, transient);
        assert(strcmp(a->text, "transient-7") == 0);
        memset(transient, 'Z', sizeof(transient) - 1);
        transient[sizeof(transient) - 1] = '\0';
        assert(strcmp(a->text, "transient-7") == 0); /* owned, not borrowed */

        ui_text_set(b, transient);
        assert(b->text[0] == 'Z');
        assert(strcmp(a->text, "transient-7") == 0); /* b did not overwrite a */
        printf("PASS (a): node owns its text (source clobber and aliasing survive)\n");
    }

    /* (b) the capacity the seam reports is the real bound: a string of
     * capacity - 1 fits whole and is NOT counted as truncated. */
    {
        struct UINode *n = ui_label("", 0, 1.0f);
        assert(n);
        int cap = ui_text_capacity();
        assert(cap > 1);

        char fits[128];
        for (int i = 0; i < cap - 1; i++)
            fits[i] = (char)('a' + (i % 26));
        fits[cap - 1] = '\0';

        int before = ui_text_truncations();
        ui_text_set(n, fits);
        assert((int)strlen(n->text) == cap - 1);
        assert(strcmp(n->text, fits) == 0);
        assert(ui_text_truncations() == before); /* exactly at the bound is not over it */
        printf("PASS (b): %d chars fit whole and are not counted\n", cap - 1);
    }

    /* (c) overflow is bounded and reported: a longer string is cut to
     * capacity - 1 with the prefix preserved, and counted once per call. */
    {
        struct UINode *n = ui_label("", 0, 1.0f);
        assert(n);
        int cap = ui_text_capacity();

        char over[256];
        for (int i = 0; i < (int)sizeof(over) - 1; i++)
            over[i] = (char)('A' + (i % 26));
        over[sizeof(over) - 1] = '\0';

        int before = ui_text_truncations();
        ui_text_set(n, over);
        assert((int)strlen(n->text) == cap - 1);      /* bounded, not overflowed */
        assert(strncmp(n->text, over, cap - 1) == 0); /* the prefix survives */
        assert(n->text[cap - 1] == '\0');             /* and it is terminated */
        assert(ui_text_truncations() == before + 1);  /* reported */

        ui_text_set(n, over);                        /* a second over-long assign */
        assert(ui_text_truncations() == before + 2); /* counted again */
        printf("PASS (c): over-long text truncates to %d chars and is counted each time\n", cap - 1);
    }

    /* (d) a truncated node is reusable: a later short assignment is whole. */
    {
        struct UINode *n = ui_label("", 0, 1.0f);
        assert(n);
        char over[256];
        memset(over, 'A', sizeof(over) - 1);
        over[sizeof(over) - 1] = '\0';
        ui_text_set(n, over);
        ui_text_set(n, "short");
        assert(strcmp(n->text, "short") == 0);
        printf("PASS (d): a node is reusable after a truncation\n");
    }

    /* (e) NULL is defined: NULL text is empty text, a NULL node is a no-op, and
     * neither counts as a truncation. */
    {
        struct UINode *n = ui_label("", 0, 1.0f);
        assert(n);
        int before = ui_text_truncations();
        ui_text_set(n, NULL);
        assert(n->text != NULL && n->text[0] == '\0');
        ui_text_set(NULL, "ignored");
        ui_text_set(NULL, NULL);
        assert(ui_text_truncations() == before);
        printf("PASS (e): NULL node is a no-op, NULL text is empty, neither truncates\n");
    }

    /* (f) the ref-buffer alias rule: a node's own text assigned back to it is a
     * re-point, not a self-copy. Content and the truncation signal are both
     * unchanged, and the node still reads its own text — this is the ref-based
     * refill path, and callers never write the rule. */
    {
        struct UINode *n = ui_label("", 0, 1.0f);
        assert(n);
        ui_text_set(n, "refilled");
        int before = ui_text_truncations();
        const char *own = n->text; /* a read is allowed; assignment goes through the seam */
        ui_text_set(n, own);
        assert(strcmp(n->text, "refilled") == 0);
        assert(n->text == own); /* still the node's own text, unmoved */
        assert(ui_text_truncations() == before);
        printf("PASS (f): the node's own text reassigned through the seam is a re-point\n");
    }

    /* (g) #2423: a BUILDER's assignment is observable through the seam. Text a
     * builder sets obeys the same bound and reports through the same truncation
     * signal as a direct assignment — because the builder calls the seam, not a
     * private copy. This is the migration's pin: a future builder that writes
     * node text directly (or past the bound) fails here. */
    {
        int cap = ui_text_capacity();

        char fits[128];
        for (int i = 0; i < cap - 1; i++)
            fits[i] = (char)('a' + (i % 26));
        fits[cap - 1] = '\0';

        int before = ui_text_truncations();
        struct UINode *btn = ui_button(fits, 0, 0, 1.0f, 0); /* a builder, not the seam directly */
        assert(btn);
        assert(strcmp(btn->text, fits) == 0);    /* whole at the bound */
        assert(ui_text_truncations() == before); /* exactly at the bound is not over it */

        char over[256];
        memset(over, 'A', sizeof(over) - 1);
        over[sizeof(over) - 1] = '\0';
        struct UINode *lbl = ui_label(over, 0, 1.0f);
        assert(lbl);
        assert((int)strlen(lbl->text) == cap - 1);   /* bounded by the seam */
        assert(ui_text_truncations() == before + 1); /* and reported by it */
        printf("PASS (g): builder-set text is bounded and reported through the seam\n");
    }

    printf("── node text seam: all cases passed ──\n");
    return 0;
}
