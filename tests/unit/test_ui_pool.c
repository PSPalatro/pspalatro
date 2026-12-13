/* UI pool exhaustion host test — #1252 (graceful NULL, no crash).
 *
 * ui_pool_alloc() returns NULL when the pool is exhausted (LOG_WARN fires;
 * no assert — see ui_pool.c). Every builder/creation site must propagate
 * NULL instead of dereferencing it. This test:
 *   (a) sanity: builders return non-NULL with a fresh pool;
 *   (b) exhaustion: allocate until ui_create returns NULL (capacity-agnostic,
 *       capped to avoid spinning forever), peak tracks the count;
 *   (c) graceful: all builders return NULL while exhausted (ASan/UBSan
 *       would abort on any deref);
 *   (d) recovery: freeing everything restores normal operation + a small
 *       tree links correctly.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"

#define EXHAUST_CAP 4096

int main(void)
{
    printf("── ui pool exhaustion (#1252) ──\n");

    memset(&g_game_state, 0, sizeof(g_game_state));
    ui_pool_init();

    /* (a) sanity with a fresh pool */
    {
        assert(ui_hbox(0, 18, 4) != NULL);
        assert(ui_vbox(0, 27, 0) != NULL);
        assert(ui_label("x", 0, 1.0f) != NULL);
        assert(ui_button("y", 0, 0, 1.0f, 0) != NULL);
        assert(ui_zstack(10, 10) != NULL);
        assert(ui_image(0, 0, 0, 8, 8, 8, 8) != NULL);
        ui_pool_init(); // release the sanity nodes
        printf("PASS (a): builders return non-NULL with fresh pool\n");
    }

    /* (b) exhaust the pool — capacity-agnostic loop until NULL */
    static struct UINode *held[EXHAUST_CAP];
    int held_count = 0;
    while (held_count < EXHAUST_CAP) {
        struct UINode *n = ui_create(UI_OBJECT);
        if (!n)
            break;
        held[held_count++] = n;
    }
    assert(held_count > 0 && held_count < EXHAUST_CAP);
    assert(ui_pool_get_peak() == held_count);
    printf("PASS (b): pool exhausts after %d nodes, peak tracks\n", held_count);

    /* (c) graceful NULL from every builder while exhausted */
    {
        assert(ui_hbox(0, 18, 4) == NULL);
        assert(ui_vbox(0, 27, 0) == NULL);
        assert(ui_label("x", 0, 1.0f) == NULL);
        assert(ui_button("y", 0, 0, 1.0f, 0) == NULL);
        assert(ui_zstack(10, 10) == NULL);
        assert(ui_image(0, 0, 0, 8, 8, 8, 8) == NULL);
        assert(ui_create(UI_OBJECT) == NULL);
        /* NULL-tolerant consumers stay safe */
        ui_add_child(NULL, NULL);
        ui_destroy(NULL);
        printf("PASS (c): all builders return NULL gracefully, no crash\n");
    }

    /* (d) recovery: free everything, builders work, tree links */
    {
        for (int i = 0; i < held_count; i++)
            ui_pool_free(held[i]);
        struct UINode *root = ui_vbox(0, 0, 1);
        struct UINode *ch = ui_label("z", 0, 1.0f);
        assert(root != NULL && ch != NULL);
        ui_add_child(root, ch);
        assert(root->child_count == 1);
        assert(root->children[0] == ch);
        ui_tree_destroy(&root);
        assert(root == NULL);
        printf("PASS (d): pool recovers, tree links and destroys\n");
    }

    /* (e) #1335: a node OWNS its text — it holds no pointer to the caller's buffer */
    {
        struct UINode *n = ui_label("", 0, 1.0f);
        struct UINode *n2 = ui_label("", 0, 1.0f);
        assert(n != NULL && n2 != NULL);

        char transient[64];
        snprintf(transient, sizeof(transient), "transient-%d", 7);
        ui_text_set(n, transient);
        assert(n->text != transient);      /* not borrowed... */
        assert(n->text == n->text_buf);    /* ...owned by the node */
        memset(transient, 'Z', sizeof(transient) - 1); /* clobber the caller's buffer */
        transient[sizeof(transient) - 1] = '\0';
        assert(strcmp(n->text, "transient-7") == 0);

        /* two nodes fed from the same source never alias each other */
        ui_text_set(n2, transient);
        assert(strlen(n2->text) == sizeof(transient) - 1 && n2->text[0] == 'Z');
        assert(strcmp(n->text, "transient-7") == 0);
        assert(n->text != n2->text && n2->text == n2->text_buf);

        ui_text_set(n2, NULL); /* NULL is empty text, not a crash */
        assert(n2->text != NULL && n2->text[0] == '\0');
        printf("PASS (e): node owns its text (source clobber and aliasing survive)\n");
    }

    /* (f) #1335: over-long text truncates to the cap loudly, never silently */
    {
        struct UINode *n = ui_label("", 0, 1.0f);
        assert(n != NULL);
        int before = ui_text_truncations();
        char long_s[128];
        memset(long_s, 'A', sizeof(long_s) - 1);
        long_s[sizeof(long_s) - 1] = '\0';
        ui_text_set(n, long_s);
        assert(strlen(n->text) == (size_t)(ui_text_capacity() - 1)); /* truncated, not overflowed */
        assert(ui_text_truncations() == before + 1);               /* counted (and LOG_WARNed) */
        ui_text_set(n, "short");
        assert(strcmp(n->text, "short") == 0); /* reusable after a truncation */
        printf("PASS (f): over-long text truncates to %d chars and is counted\n", ui_text_capacity() - 1);
    }

    /* (g) #1335: the pool generation (what makes a cached node ref safe) bumps on
     * every alloc/free/init — a cached pointer is re-resolved after each. */
    {
        int g0 = ui_pool_generation();
        struct UINode *n = ui_create(UI_OBJECT);
        assert(n != NULL);
        int g1 = ui_pool_generation();
        assert(g1 != g0); /* alloc: a name may now resolve where it did not before */
        ui_pool_free(n);
        assert(ui_pool_generation() != g1); /* free: the slot can be recycled */
        ui_pool_init();
        printf("PASS (g): pool generation bumps on alloc/free/init\n");
    }

    /* (h) #2302: init-with-live-tree must not corrupt the free-list. Build a
     * tree (children arrays live), init WITHOUT destroying (the old
     * blinds-style hazard), destroy after (the rebuild pattern), then drain:
     * every handed-out pointer must be distinct — a slot handed out twice is
     * two live nodes aliasing one slot. */
    {
        ui_pool_init();
        struct UINode *root = ui_vbox(0, 0, 0);
        struct UINode *a = ui_label("a", 0, 1.0f);
        struct UINode *b = ui_label("b", 0, 1.0f);
        struct UINode *g0 = ui_label("g0", 0, 1.0f);
        struct UINode *g1 = ui_label("g1", 0, 1.0f);
        assert(root && a && b && g0 && g1);
        ui_add_child(root, a);
        ui_add_child(root, b);
        ui_add_child(a, g0);
        ui_add_child(a, g1);
        ui_pool_init();   /* no destroy — the hazard */
        ui_destroy(root); /* rebuild pattern: destroy-after-reset */
        static struct UINode *seen[EXHAUST_CAP];
        int n = 0;
        while (n < EXHAUST_CAP) {
            struct UINode *nd = ui_create(UI_OBJECT);
            if (!nd)
                break;
            seen[n++] = nd;
        }
        assert(n > 0 && n < EXHAUST_CAP);
        int dups = 0;
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++)
                if (seen[i] == seen[j])
                    dups++;
        assert(dups == 0); /* no slot handed out twice */
        printf("PASS (h): init-with-live-tree keeps every slot distinct (%d nodes)\n", n);
        ui_pool_init(); /* leave the pool clean for whatever runs next */
    }

    printf("OK: ui pool exhaustion + text ownership (#1335)\n");
    return 0;
}
