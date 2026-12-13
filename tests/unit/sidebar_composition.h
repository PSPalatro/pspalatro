/* sidebar_composition.h — the shared body of the per-host composition tests (#2466).
 *
 * The sidebar's frame belongs to the sidebar module: docs/design/specs/sidebar.md
 * documents it as 4,0,118,272, and no host may establish a different origin or
 * patch the root after layout. The defect this catches is not "a rect is wrong"
 * but "a rect can be wrong while the golden and the tree both look plausible":
 * cashout laid the panel out at x=0 and moved the root to x=4 afterwards, so the
 * panel and its values lined up but every widget overlay stayed 4px left.
 *
 * Each host suite therefore drives the real builder in its own production
 * sequence (build → ui_layout at 480x272 → ui_update_sidebar_data) and asks two
 * questions of the drawn rects:
 *   (a) is the sidebar's frame the documented one?
 *   (b) does every widget's drawn rect contain its value's drawn rect?
 *
 * Static functions in a header so four link sets share one definition of the
 * seam without a new library or a fifth test binary to keep in sync.
 */
#pragma once

#include <stdio.h>
#include "global.h"
#include "ui.h"
#include "ui/sidebar.h"
#include "ui/ui_ids.h"

static struct UINode *sidebar_composition_find_ud(struct UINode *n, int ud) {
    if (!n)
        return NULL;
    if (n->userdata == ud)
        return n;
    for (int i = 0; i < n->child_count; i++) {
        struct UINode *f = sidebar_composition_find_ud(n->children[i], ud);
        if (f)
            return f;
    }
    return NULL;
}

static int sidebar_composition_contains(const struct UINode *tile, const struct UINode *value) {
    const float eps = 0.5f;
    return value->x >= tile->x - eps && value->y >= tile->y - eps && value->x + value->w <= tile->x + tile->w + eps &&
           value->y + value->h <= tile->y + tile->h + eps;
}

/* Returns the number of failed assertions (0 = the host composes correctly). */
static int sidebar_composition_check(struct UINode *root, const char *host) {
    int failures = 0;
    struct UINode *sb = ui_find_by_id(root, UI_ID_SIDEBAR_SHARED);
    if (!sb) {
        printf("  FAIL %s: no sidebar root (id %d) in the built tree\n", host, UI_ID_SIDEBAR_SHARED);
        return 1;
    }
    if (sb->x != SIDEBAR_X || sb->y != SIDEBAR_Y || sb->w != SIDEBAR_W || sb->h != SIDEBAR_H) {
        printf("  FAIL %s: sidebar frame %.0f,%.0f %.0fx%.0f, documented %d,%d %dx%d\n", host, sb->x, sb->y, sb->w,
               sb->h, SIDEBAR_X, SIDEBAR_Y, SIDEBAR_W, SIDEBAR_H);
        failures++;
    }

    /* Band 20's occupant is the phase's (§6.2: "In the shop, 20 holds the
     * next-blind preview and 2 becomes the shop sign"). The chips × mult pair is
     * the hand cluster, which the shop does not build — there is no hand in play —
     * so asserting it there would be asserting a node the phase deliberately omits.
     * The shop's band-20 values are the preview's two rows, and the band is their
     * tile; they are checked below instead. */
    int shop_band = sidebar_composition_find_ud(root, SIDEBAR_UD_SHOP_NEXT_BLIND) != NULL;

    static const struct {
        int tile_id;
        int value_ud;
        const char *what;
    } pairs[] = {
        {UI_ID_SIDEBAR_START + 4, 5, "score value"},      {UI_ID_SIDEBAR_START + 5, 7, "chips value"},
        {UI_ID_SIDEBAR_START + 6, 8, "mult value"},       {UI_ID_SIDEBAR_START + 20, 9, "hands value"},
        {UI_ID_SIDEBAR_START + 21, 10, "discards value"}, {UI_ID_SIDEBAR_START + 22, 11, "wallet value"},
        {UI_ID_SIDEBAR_START + 23, 12, "ante value"},     {UI_ID_SIDEBAR_START + 24, 13, "round value"},
    };
    for (size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++) {
        if (shop_band && (pairs[i].value_ud == 7 || pairs[i].value_ud == 8))
            continue; /* the shop's band 20 is the preview, not the hand cluster */
        struct UINode *tile = ui_find_by_id(root, pairs[i].tile_id);
        struct UINode *value = sidebar_composition_find_ud(root, pairs[i].value_ud);
        if (!tile || !value) {
            printf("  FAIL %s: %s is missing (tile id %d %s, userdata %d %s)\n", host, pairs[i].what, pairs[i].tile_id,
                   tile ? "found" : "absent", pairs[i].value_ud, value ? "found" : "absent");
            failures++;
            continue;
        }
        if (!sidebar_composition_contains(tile, value)) {
            printf("  FAIL %s: %s rect %.0f,%.0f %.0fx%.0f is outside its tile id %d at %.0f,%.0f %.0fx%.0f\n", host,
                   pairs[i].what, value->x, value->y, value->w, value->h, pairs[i].tile_id, tile->x, tile->y, tile->w,
                   tile->h);
            failures++;
        }
    }
    if (shop_band) {
        /* The preview's two rows sit in band 20, over the hand cluster's rows. */
        static const int preview_ud[] = {SIDEBAR_UD_SHOP_NEXT_BLIND, SIDEBAR_UD_SHOP_NEXT_SCORE};
        SidebarRect band;
        if (!sidebar_band_rect(SIDEBAR_BAND_HAND, &band)) {
            printf("  FAIL %s: band %d has no rect\n", host, SIDEBAR_BAND_HAND);
            failures++;
        } else {
            for (size_t i = 0; i < sizeof(preview_ud) / sizeof(preview_ud[0]); i++) {
                struct UINode *v = sidebar_composition_find_ud(root, preview_ud[i]);
                if (!v) {
                    printf("  FAIL %s: next-blind preview row (userdata %d) is missing in the shop\n", host,
                           preview_ud[i]);
                    failures++;
                    continue;
                }
                struct UINode band_tile = {0};
                band_tile.x = band.x;
                band_tile.y = band.y;
                band_tile.w = band.w;
                band_tile.h = band.h;
                if (!sidebar_composition_contains(&band_tile, v)) {
                    printf("  FAIL %s: preview row %.0f,%.0f %.0fx%.0f escapes band %d at %.0f,%.0f %.0fx%.0f\n", host,
                           v->x, v->y, v->w, v->h, SIDEBAR_BAND_HAND, band.x, band.y, band.w, band.h);
                    failures++;
                }
            }
        }
    }
    if (failures == 0)
        printf("  %s: sidebar frame %d,%d %dx%d; %zu widget(s) share their tile with their value%s\n", host, SIDEBAR_X,
               SIDEBAR_Y, SIDEBAR_W, SIDEBAR_H, sizeof(pairs) / sizeof(pairs[0]), shop_band ? " (shop preview)" : "");
    return failures;
}
