#include "global.h"
#include "hal/hal_kernel.h"

#ifdef TEST_MODE

typedef struct { const char *name; int passed; const char *note; } TestResult;

static TestResult g_test_results[MAX_TEST_RESULTS];
static int g_test_count = 0;

static void test_record(const char *name, int passed, const char *note)
{
    g_test_results[g_test_count].name = name;
    g_test_results[g_test_count].passed = passed;
    g_test_results[g_test_count].note = note;
    g_test_count++;
}

void test_runner_run(void)
{
    DEBUG_PRINTF("TEST_MODE: running deterministic tests\n");

    rng_seed(&g_game_rng, 123456789);

    {
        struct Card c = {0};
        c.enhancement = CARD_ENHANCEMENT_STONE;
        int passed = (game_util_get_card_original_chips(&c) == 50);
        test_record("card_original_chips_stone", passed, passed ? "ok" : "expected 50");
    }

    {
        struct Card c = {0};
        c.enhancement = CARD_ENHANCEMENT_NONE;
        c.rank = CARD_RANK_ACE;
        c.extra_chips = 7;
        int actual = game_util_get_card_chips(&c);
        int expected = 11 + 7;
        int passed = (actual == expected);
        test_record("card_chips_extra", passed, passed ? "ok" : "mismatch");
    }

    {
        struct Card a = {0}, b = {0};
        a.enhancement = b.enhancement = CARD_ENHANCEMENT_NONE;
        a.rank = CARD_RANK_6; b.rank = CARD_RANK_6;
        int passed = game_util_are_2_cards_same_rank(&a, &b);
        test_record("2_cards_same_rank_true", passed, passed ? "ok" : "expected true");

        b.rank = CARD_RANK_7;
        passed = !game_util_are_2_cards_same_rank(&a, &b);
        test_record("2_cards_same_rank_false", passed, passed ? "ok" : "expected false");
    }

    {
        struct Card a = {0}, b = {0};
        a.enhancement = b.enhancement = CARD_ENHANCEMENT_NONE;
        a.rank = CARD_RANK_5; b.rank = CARD_RANK_6;
        int p1 = game_util_are_cards_rank_consecutive(&a, &b);
        b.rank = CARD_RANK_4;
        int p2 = game_util_are_cards_rank_consecutive(&a, &b);
        int passed = (p1 && p2);
        test_record("ranks_consecutive_both", passed, passed ? "ok" : "expected both true");
    }

    {
        float pos0 = game_util_get_item_position(0, 3, 10.0f, 200.0f, 120.0f);
        int p0 = fabsf(pos0 - 10.0f) < 0.01f;
        test_record("item_position_branch1_i0", p0, p0 ? "ok" : "mismatch");

        float pos1 = game_util_get_item_position(1, 3, 10.0f, 200.0f, 120.0f);
        float expected1 = 10.0f + (1 * (200.0f - 120.0f) / (3 - 1));
        int p1 = fabsf(pos1 - expected1) < 0.01f;
        test_record("item_position_branch1_i1", p1, p1 ? "ok" : "mismatch");
    }

    {
        g_game_state.jokers.joker_count = 2;
        g_game_state.jokers.negative_count = 0;
        g_game_state.economy.joker_slots = 3;
        int passed = game_util_is_joker_slot_available();
        test_record("joker_slot_available", passed, passed ? "ok" : "expected true");
    }

    int all_passed = 1;
    for (int i = 0; i < g_test_count; i++) if (!g_test_results[i].passed) all_passed = 0;

    FILE *tf = fopen("test_results.json", "w");
    if (tf) {
        fprintf(tf, "{\n  \"status\": \"%s\",\n  \"tests\": [\n", all_passed ? "ok" : "fail");
        for (int i = 0; i < g_test_count; i++) {
            fprintf(tf, "    {\"name\": \"%s\", \"passed\": %s, \"note\": \"%s\"}%s\n",
                g_test_results[i].name,
                g_test_results[i].passed ? "true" : "false",
                g_test_results[i].note,
                (i == g_test_count-1) ? "" : ",");
        }
        fprintf(tf, "  ]\n}\n");
        fclose(tf);
    }

    DEBUG_PRINTF("TEST_MODE: tests written, waiting for host signal (test_done.flag)\n");
    for (int waited = 0; waited < 60; waited++)
    {
        FILE *done = fopen("test_done.flag", "r");
        if (done) { fclose(done); break; }
        hal_kernel_delay_thread(1000000);
    }
}

#endif // TEST_MODE
