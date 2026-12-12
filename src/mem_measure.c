// mem_measure.c — MEM_MEASURE: deterministic worst-case memory walk
// ═════════════════════════════════════════════════════════════════════════
//  Closes AC1/AC4 of the #671 memory audit (reopen issue PSP-12): a DEBUG
//  build boots, then a scripted walk drives the worst-case pressure screens —
//  main menu → shop at max slots (6 singles + 4 boosters + voucher) → booster
//  open (Buffoon Mega, 4 cards) → full collection (category/list/detail) →
//  ingame with a full hand + full joker belt — and appends one memory
//  snapshot line per stage to mem_report.txt in the isolated test game dir
//  (ms0:/PSP/GAME/PSPalatroBGTest/). Snapshot fields:
//
//    free/maxblock   — sceKernelTotalFreeMemSize/MaxFreeMemSize (real
//                      kernel view; on PPSSPP reflects the emulated model)
//    heap_carve      — mallinfo().arena: the game's heap carve in use
//    heap_peak       — g_dbg_mem_peak: running peak of tracked malloc bytes
//                      (dbg_mem.c; conservative — frees don't decrement)
//    heap_live       — g_dbg_mem_allocated: ever-allocated sum (upper bound)
//    allocs/frees    — tracked call counts
//    ui_used/peak    — UI node pool occupancy / running peak (AC4)
//    stage/…/shop_boosters — game state at the snapshot (verifies that the
//                      intended worst-case pressure was actually applied)
//
//  Build: make DEBUG=1 MEM_MEASURE=1 FRAMEBUFFER_DUMP=1 deploy PSP_GAME_DIR=...
//  (FRAMEBUFFER_DUMP additionally captures one sweep_NN.raw per stage.)
//  The game self-exits after the walk; the harness waits for mem_report.txt.
//  Reconcile the numbers against the ELF-measured allocation catalog from
//  #671 (static image ~11.55 MiB + heap carve 11.5 MiB vs 24 MiB usable).
//  NOTE (PSP-13): DEBUG builds clamp PSP_HEAP_SIZE_KB to 11 MiB so the carve
//  still fits the 24 MiB partition with the heavier DEBUG static image —
//  mallinfo().arena below reports the DEBUG clamp, not the release 11.5.

#include "global.h"
#include <pspiofilemgr.h>
#include <malloc.h>

#ifdef MEM_MEASURE

#ifdef FRAMEBUFFER_DUMP
static void assetpoc_dump_sweep(int variant); // defined in main.c (same TU)
#endif

void game_run_frame(void); // defined in main.c (same TU), after the include block

#define MEM_REPORT_PATH "ms0:/PSP/GAME/PSPalatroBGTest/mem_report.txt"

// True in-use heap high-water: mallinfo().uordblks sampled per snapshot.
// (g_dbg_mem_peak is cumulative — frees never decrement it — so it bounds
// total ever-allocated, not the concurrent footprint.)
static size_t s_uord_peak = 0;

static void mem_measure_snapshot(const char *label, int variant)
{
    uint32_t total_free = hal_kernel_total_free_mem_size() / 1024;
    uint32_t max_block = hal_kernel_max_free_mem_size() / 1024;
    struct mallinfo mi = mallinfo();
    if ((size_t)mi.uordblks > s_uord_peak)
        s_uord_peak = (size_t)mi.uordblks;
    char buf[640];
    int n = snprintf(buf, sizeof(buf),
                     "[%s] frame=%u free=%uKB maxblock=%uKB heap_carve=%uKB heap_peak=%uKB heap_live=%uKB "
                     "uord_cur=%uKB uord_peak=%uKB allocs=%d frees=%d ui_used=%d ui_peak=%d "
                     "stage=%d substage=%d overlay=%d wealth=%d jokers=%d consumables=%d hand=%d "
                     "shop_items=%d shop_boosters=%d\n",
                     label, (unsigned)g_global_frame_ticks, (unsigned)total_free, (unsigned)max_block,
                     (unsigned)(mi.arena / 1024), (unsigned)(g_dbg_mem_peak / 1024),
                     (unsigned)(g_dbg_mem_allocated / 1024), (unsigned)(mi.uordblks / 1024),
                     (unsigned)(s_uord_peak / 1024), g_dbg_mem_alloc_count, g_dbg_mem_free_count,
                     ui_pool_get_used(), ui_pool_get_peak(), (int)g_game_state.stage_state.stage,
                     (int)g_game_state.stage_state.sub_stage, g_active_overlay,
                     g_game_state.economy.wealth, g_game_state.jokers.joker_count,
                     g_game_state.consumables.item_count, g_game_state.hand.card_count,
                     g_game_state.shop.total_items, g_game_state.shop.total_boosters);
    int fd = sceIoOpen(MEM_REPORT_PATH, PSP_O_CREAT | PSP_O_WRONLY | PSP_O_APPEND, 0777);
    if (fd >= 0) {
        sceIoWrite(fd, buf, (SceSize)n);
        sceIoClose(fd);
    } else {
        DEBUG_PRINTF("MEM_MEASURE: report open failed (%d) for %s\n", fd, MEM_REPORT_PATH);
    }
#ifdef FRAMEBUFFER_DUMP
    assetpoc_dump_sweep(variant);
#endif
}

static void mem_measure_frames(int n)
{
    for (int i = 0; i < n; i++)
        game_run_frame();
}

static void mem_measure_run(void)
{
    // Deterministic RNG: shop/booster/collection generation must be
    // reproducible across boots (same convention as RENDER_TEST).
    game_util_rng_seed(123456789u);

    // Stage 0: boot baseline — heap right after init, before any UI tree.
    mem_measure_snapshot("00_boot", 0);

    // Stage 1: main menu (the biggest persistent tree).
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
    g_game_state.ui_anim.menu_ticks = 0;
    mem_measure_frames(90);
    mem_measure_snapshot("01_menu", 1);

    // Worst-case run state: fat wallet + full 5-joker belt + consumables,
    // so every shop sidebar/zone renders at max occupancy.
    g_game_state.economy.wealth = 999;
    for (int jt = 0; jt < 5; jt++) {
        struct Joker jk;
        memset(&jk, 0, sizeof(jk));
        jk.type = jt;
        game_init_joker(&jk, true);
        game_add_joker(&jk);
    }
    memset(&g_game_state.consumables.items[0], 0, sizeof(struct ConsumableItem));
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = 0;
    memset(&g_game_state.consumables.items[1], 0, sizeof(struct ConsumableItem));
    g_game_state.consumables.items[1].type = ITEM_TYPE_PLANET;
    g_game_state.consumables.items[1].planet.type = 0;
    g_game_state.consumables.item_count = 2;

    // Stage 2: shop at max slots (settings: shop_item_slots=6,
    // shop_booster_slots=4 → 6 singles + 4 boosters + 1 voucher).
    // Stage switch is deferred via a 0.3 s fade; 90 frames covers it.
    game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
    mem_measure_frames(90);
    mem_measure_snapshot("02_shop", 2);

    // Stage 3: booster open — Buffoon Mega (4 joker cards, biggest pick UI).
    // game_go_to_stage(SHOP, BOOSTER_HAND) calls game_init_booster_items()
    // itself (same-stage substage path, game_state.c).
    g_game_state.shop.opened_booster.type = BOOSTER_PACK_TYPE_BUFFOON;
    g_game_state.shop.opened_booster.size = BOOSTER_PACK_SIZE_MEGA;
    game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_HAND);
    mem_measure_frames(150); // reveal (15 f/slot) + materialize settle
    mem_measure_snapshot("03_booster_open", 3);

    // Stages 4-6: full collection — every card/joker/tarot/planet/spectral
    // discovered, then category → list → detail sub-stages. The cross-stage
    // warp must COMPLETE first (its switch hides any overlay), so show the
    // collection overlay after the fade, not before.
    memset(g_game_state.discoveries.discovered_jokers, 0xFF, JOKER_TYPE_COUNT);
    memset(g_game_state.discoveries.discovered_tarots, 0xFF, TAROT_TYPE_COUNT);
    memset(g_game_state.discoveries.discovered_planets, 0xFF, PLANET_TYPE_COUNT);
    memset(g_game_state.discoveries.discovered_spectrals, 0xFF, SPECTRAL_TYPE_COUNT);
    g_game_state.discovered_editions = 0xFF;
    game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
    mem_measure_frames(40); // fade-out + switch (0.3 s) + menu settle
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION;
    ui_show_overlay(OVERLAY_COLLECTION);
    mem_measure_frames(30);
    mem_measure_snapshot("04_coll_category", 4);
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION_LIST;
    mem_measure_frames(30);
    mem_measure_snapshot("05_coll_list", 5);
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION_DETAIL;
    mem_measure_frames(30);
    mem_measure_snapshot("06_coll_detail", 6);

    // Stage 7: ingame — hand topped up to hand_size (the round-start draw
    // may already have filled it) + the full belt visible. Warping to ingame
    // with no run started leaves the deck empty, so top up explicitly.
    game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND);
    mem_measure_frames(60);
    static struct Card s_hand[8];
    int hand_slots = g_settings.hand_size;
    if (hand_slots > 8)
        hand_slots = 8;
    int to_add = hand_slots - g_game_state.hand.card_count;
    if (to_add > 8)
        to_add = 8;
    for (int i = 0; i < to_add; i++) {
        memset(&s_hand[i], 0, sizeof(struct Card));
        s_hand[i].rank = i % 13;
        s_hand[i].suit = i % 4;
        game_init_draw_object(&s_hand[i].draw);
        game_add_card_to_hand(&s_hand[i]);
    }
    mem_measure_frames(90);
    mem_measure_snapshot("07_ingame", 7);

    // Final: the running peaks across the whole walk.
    mem_measure_snapshot("99_final", 8);
}

#endif // MEM_MEASURE
