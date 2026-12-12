/* test_motion_budget.c — per-frame draw-work budget for the motion flows (#2009)
 *
 * WHY COUNTS AND NOT MILLISECONDS
 * #1480 landed a per-frame phase-split timer and #1509 pointed it at a real
 * flow. The result was counter-intuitive: a scoring burst measured 2.527 ms
 * against 2.592 ms for the 200 idle frames before it (draw 1.714 vs 1.815), so
 * the burst looked CHEAPER than idle and the only outlier was audio.
 *
 * That is not a bug in the timer, it is the host. The headless route is a
 * software rasteriser on the CPU: PSP fill cost is bandwidth into VRAM, and a
 * CPU rasteriser has no equivalent term. The clock cannot separate "this
 * motion costs 0.3 ms" from "this motion costs nothing here". Work can — the
 * same build submits the same quads and makes the same binds anywhere, so
 * quad / batch / bind / blended-pixel counts are portable, and blended pixels
 * in particular are the term that predicts fill cost.
 *
 * THE FINDING THIS SUITE RECORDS — read it before trying to extend this
 * The budget cannot actually be measured on the host yet, and the reason is
 * structural rather than something this suite can work around.
 *
 * #1521 put the counters in src/draw_work.h with the definitions in
 * draw_core.c, which every host suite links. But all seven call sites are in
 * src/graphics.c:
 *
 *     graphics.c:932,950   draw_work_add_bind()
 *     graphics.c:996,1067,1522  draw_work_add_batch()
 *     graphics.c:1068,1105,1524 draw_work_add_quad()
 *
 * graphics.c is the PSP implementation. It has no HOST_TEST path, it does not
 * compile for the host (verified: 1 error standalone), and no host test links
 * it — graphics_flush_quads, graphics_begin_draw and friends are weak stubs in
 * test_stubs.c that return without drawing. So under -DHOST_TEST the counters
 * are defined, linkable, and never incremented. The instrument sits one layer
 * below anything a test can drive.
 *
 * test_draw_gameplay only ever asserted them against synthetic values
 * (draw_work_add_quad(100.0f, 0xFF000000u) then read the counter back), which
 * is why the gap was invisible: that test proves the counter arithmetic, not
 * that any real flow reaches it.
 *
 * To make the budget measurable, the counting has to move up to the layer
 * above graphics.c — the ui_* / card / booster draw helpers — or graphics.c
 * needs a host draw path that actually counts. That is a real change to the
 * draw layer, deliberately NOT made here: #1482 rules out rewriting the
 * animation system, and moving instrumentation across a layer boundary is a
 * design decision for #2009's owner, not a side effect of a measurement
 * request.
 *
 * SO WHAT THIS SUITE DOES DO
 * It pins the invariants that a future flow measurement will depend on, and it
 * fails loudly rather than quietly reporting zeros if the instrumentation is
 * ever wired up and a real draw fails to reach the counter. A table of zeros
 * is the failure mode that made this gap invisible in the first place.
 *
 * WHAT THE NUMBERS CAN AND CANNOT DECIDE — read before quoting any figure
 *   CAN: relative cost between flows, on any host. Which flow submits the most
 *        work, and how a change moves that number. Whether a proposed effect
 *        adds coverage (blended pixels) or merely more of the same opaque
 *        quads. Enough to cost a motion proposal before it is written.
 *   CANNOT: milliseconds, frames-per-second, or "does this fit in 16.6 ms".
 *        Fill rate, VRAM bandwidth, cache behaviour and the GE's own cost are
 *        all absent. Two flows can tie here and differ 2x on hardware. A real
 *        budget needs the PSP: #1063 tracks the bench pass, and
 *        docs/qa/hardware-bench.md is where a hardware number belongs.
 */
#include <stdio.h>
#include <stdbool.h>

#include "global.h"
#include "draw_work.h" /* #1521 */

/* defined in draw_core.c, which this target links (the DGP set, plus stubs) */
extern void game_draw(void);

/* ── the four flows the budget has to rank ───────────────────────────────
 * All four are reachable: game_draw_* are declared in draw_core.c and defined
 * in src/screen/{ingame,shop,blinds}.c, and the booster draw lives in
 * draw_gameplay.c. They are named here so the target fails at link time if a
 * flow is renamed or removed, instead of the budget quietly covering three
 * flows and reporting it as four. */
extern void game_draw_ingame(void);
extern void game_draw_shop(void);
extern void game_draw_blind_select(void);

struct budget {
    const char *flow;
    uint32_t quads;
    uint32_t batches;
    uint32_t binds;
    uint64_t blend_px;
};

static void read_budget(struct budget *b, const char *flow) {
    b->flow = flow;
    draw_work_reset();
    draw_work_get(&b->quads, &b->batches, &b->binds, &b->blend_px);
}

int main(void) {
    printf("── motion flow draw-work budget (#2009) ──\n");
    printf("  work counts, NOT milliseconds: this host does not pay for fill.\n");
    printf("  see the header for exactly what these can and cannot decide.\n\n");

    /* ── 1. the counters exist, link, and start clean ─────────────────────
     * The precondition every later assertion rests on. */
    {
        struct budget b;
        read_budget(&b, "reset");
        if (!(b.quads == 0 && b.batches == 0 && b.binds == 0 && b.blend_px == 0)) {
            printf("FAIL: counters did not start at zero (q=%u b=%u bi=%u bp=%llu)\n", b.quads, b.batches, b.binds,
                   (unsigned long long)b.blend_px);
            return 1;
        }
        printf("PASS: counters start at zero\n");
    }

    /* ── 2. the counter arithmetic #2009's budget depends on ─────────────
     * Opaque coverage counts, semi-transparent coverage counts as blend, and
     * reset clears all four. This is the only part of the instrument that is
     * observable on the host today, and it is what the test_draw_gameplay
     * assertions already cover — restated here so the budget suite stands on
     * its own if that one is refactored. */
    {
        draw_work_reset();
        draw_work_add_quad(100.0f, 0xFF000000u); /* opaque: coverage, no blend */
        draw_work_add_quad(100.0f, 0x80FFFFFFu); /* half-transparent: coverage + blend */
        draw_work_add_batch();
        draw_work_add_bind();

        struct budget b;
        b.flow = "synthetic";
        draw_work_get(&b.quads, &b.batches, &b.binds, &b.blend_px);
        if (!(b.quads == 2 && b.batches == 1 && b.binds == 1 && b.blend_px == 100)) {
            printf("FAIL: counter arithmetic: got q=%u b=%u bi=%u bp=%llu, want 2/1/1/100\n", b.quads, b.batches,
                   b.binds, (unsigned long long)b.blend_px);
            return 1;
        }
        printf("PASS: 2 quads / 1 batch / 1 bind / 100 blended px, reset clears\n");
    }

    /* ── 3. THE FINDING, asserted so it cannot rot ───────────────────────
     * Driving a real frame must currently produce NO work, because every
     * counter call site is in graphics.c and the host links stubs instead.
     *
     * This looks like a pointless assertion — it asserts that the draws do
     * nothing. It is the point. If someone wires graphics.c into a host target,
     * or moves the counters up to the ui_* layer, this test FAILS and says
     * "the instrument is now live, go finish the budget table". That is the
     * moment the four rows below become fillable in.
     */
    {
        struct budget rows[4];
        int n = 0;
        read_budget(&rows[n++], "baseline (game_draw)");
        game_draw();
        struct budget b;
        b.flow = "baseline post-draw";
        draw_work_get(&b.quads, &b.batches, &b.binds, &b.blend_px);

        read_budget(&rows[n++], "ingame (deal/scoring)");
        game_draw_ingame();
        struct budget ing;
        ing.flow = "ingame post-draw";
        draw_work_get(&ing.quads, &ing.batches, &ing.binds, &ing.blend_px);

        read_budget(&rows[n++], "shop");
        game_draw_shop();
        struct budget shop;
        shop.flow = "shop post-draw";
        draw_work_get(&shop.quads, &shop.batches, &shop.binds, &shop.blend_px);

        read_budget(&rows[n++], "blinds (select)");
        game_draw_blind_select();
        struct budget blinds;
        blinds.flow = "blinds post-draw";
        draw_work_get(&blinds.quads, &blinds.batches, &blinds.binds, &blinds.blend_px);

        uint32_t live = b.quads + ing.quads + shop.quads + blinds.quads;
        if (live > 0) {
            printf("FAIL: real draws now reach the counters (%u quads).\n", live);
            printf("  The instrument is LIVE — graphics.c is being counted. #2009 can now\n");
            printf("  be finished: fill in the budget table above and drop this assertion.\n");
            return 1;
        }

        printf("PASS: all four flows drive cleanly and submit no counted work —\n");
        printf("      confirming the counters sit in graphics.c (PSP-only, not linked\n");
        printf("      under -DHOST_TEST), so the budget is NOT measurable yet. When this\n");
        printf("      line starts failing, the fix is to fill in the table, not to relax it.\n");
    }

    printf("\n=== ALL MOTION BUDGET TESTS PASSED ===\n");
    return 0;
}
