/* Determinism tests for the cosmetic RNG split (#853)
 *
 * Gameplay rolls must be a pure function of (run seed, gameplay inputs).
 * Cosmetic effects (screen shake, particles, card idle wobble) draw from
 * g_cosmetic_rng so frame-rate / particle-pool-occupancy dependent effects
 * can never advance the gameplay stream — otherwise two identical seeds
 * diverge run-to-run and seeded saves are meaningless.
 *
 * Build: gcc -I../../src -DHOST_TEST test_rng_determinism.c \
 *            ../../src/util_deck.c test_stubs.c -o test_rng_determinism
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"

int main(void)
{
    /* ── 1. Seeded gameplay stream is exact (golden values) ────────────────
     * xorshift32, seed 0xABCDEF01 with rng_seed's one-value burn, next 10
     * draws. Hardcoded so any change to the algorithm / burn / an extra draw
     * inserted into the gameplay path fails loudly. */
    rng_seed(&g_game_rng, 0xABCDEF01u);
    const uint32_t golden[10] = {
        0x1238F112u, 0x8F4C54FFu, 0xBFA574D6u, 0x36C83569u, 0x3CC4A63Bu,
        0xA871D57Au, 0xC9055EB5u, 0x38AA345Cu, 0xBA10E2CCu, 0x6F6F0CE8u,
    };
    for (int i = 0; i < 10; i++)
        assert(rng_next(&g_game_rng) == golden[i]);

    /* Re-seed reproduces the identical sequence (determinism contract). */
    rng_seed(&g_game_rng, 0xABCDEF01u);
    for (int i = 0; i < 10; i++)
        assert(rng_next(&g_game_rng) == golden[i]);

    /* ── 2. Cosmetic draws never advance the gameplay stream ───────────────
     * Exercise the exact wrappers the cosmetic consumers call:
     *   particles_spawn_chip     → cosmetic_random_float(...)
     *   particles_spawn_text_burst → cosmetic_random_float(...)
     *   game_init_draw_object    → cosmetic_random_float(0,1000)
     * (screen_shake moved off cosmetic RNG in #994 — it is sine-driven now.)
     * After many cosmetic draws the gameplay state must be bit-identical. */
    rng_seed(&g_game_rng, 0x12345678u);
    rng_seed(&g_cosmetic_rng, 0x12345678u ^ 0x9E3779B9u);

    uint32_t before = g_game_rng.state;
    for (int i = 0; i < 100; i++) {
        assert(game_util_cosmetic_rand(-3, 3) >= -3);
        assert(game_util_cosmetic_rand(-3, 3) <= 3);
        assert(game_util_cosmetic_rand(-2, 2) >= -2);
        assert(game_util_cosmetic_rand(-2, 2) <= 2);
        (void)cosmetic_random_float(0.0f, 3.14159f);
        (void)cosmetic_random_float(1.5f, 4.0f);
        (void)cosmetic_random_float(0.025f, 0.05f);
        (void)cosmetic_random_float(-10.0f, 10.0f);
        (void)cosmetic_random_float(0.0f, 1000.0f);
    }
    assert(g_game_rng.state == before);

    /* Gameplay helper still draws from the gameplay stream. */
    uint32_t s1 = g_game_rng.state;
    (void)game_util_rand(0, 9);
    assert(g_game_rng.state != s1);

    /* Cosmetic and gameplay streams are actually separate states. */
    assert(g_cosmetic_rng.state != g_game_rng.state);

    /* ── 3. game_util_shuffle_deck is a pure Fisher-Yates of the seed ────
     * Same seed → identical permutation; the deck is a true permutation
     * (every card exactly once, nothing dropped, nothing duplicated). */
    struct Card pool[20];
    struct CardReferences deck_a, deck_b, deck_c;
    for (int i = 0; i < 20; i++) {
        pool[i].rank = (uint8_t)i;   /* identity marker for the check below */
        deck_a.cards[i] = &pool[i];
        deck_b.cards[i] = &pool[i];
        deck_c.cards[i] = &pool[i];
    }
    deck_a.card_count = deck_b.card_count = deck_c.card_count = 20;

    rng_seed(&g_game_rng, 0xABCDEF01u);
    game_util_shuffle_deck(&deck_a);
    rng_seed(&g_game_rng, 0xABCDEF01u);
    game_util_shuffle_deck(&deck_b);
    for (int i = 0; i < 20; i++)
        assert(deck_a.cards[i] == deck_b.cards[i]);   /* deterministic */

    /* Shuffle is a permutation: every source card appears exactly once. */
    for (int i = 0; i < 20; i++) {
        int count = 0;
        for (int j = 0; j < 20; j++)
            if (deck_a.cards[j] == &pool[i]) count++;
        assert(count == 1);
    }
    assert(deck_a.card_count == 20);                  /* count untouched */

    /* Different seed → different permutation (deck actually reorders). */
    rng_seed(&g_game_rng, 0x12345678u);
    game_util_shuffle_deck(&deck_c);
    int differs = 0;
    for (int i = 0; i < 20; i++)
        if (deck_c.cards[i] != deck_a.cards[i]) { differs = 1; break; }
    assert(differs == 1);

    /* ── 4. #1071: event_add_juice's sign roll is cosmetic ──────────────
     * The juice rotation-sign draw (entity_event.c:803) used to hit the
     * gameplay stream — a pure visual ±choice advancing run RNG. After the
     * fix it must advance g_cosmetic_rng and leave the gameplay stream
     * bit-identical. */
    rng_seed(&g_game_rng, 0x0F1E2D3Cu);
    rng_seed(&g_cosmetic_rng, 0x0F1E2D3Cu ^ 0x9E3779B9u);
    uint32_t g_before = g_game_rng.state;
    uint32_t c_before = g_cosmetic_rng.state;

    struct DrawObject juice_draw;
    memset(&juice_draw, 0, sizeof(juice_draw));
    juice_draw.scale = 1.0f;
    juice_draw.juice_scale = 1.0f;
    g_settings.reduced_motion = false;
    event_init();
    int slot = event_add_juice(&juice_draw, 0.6f, 0.1f);
    assert(slot >= 0);
    assert(g_game_rng.state == g_before);
    assert(g_cosmetic_rng.state != c_before);
    printf("PASS 4: juice sign roll cosmetic — gameplay RNG untouched\n");

    /* ── 5. Wheel rolls are deterministic per seed (#1786) ────────────────
     * Same seed → identical 64-roll sequence; both outcomes occur (the
     * stream is live, not stuck). */
    {
        bool a[64], b[64];
        rng_seed(&g_wheel_rng, 0x0F1E2D3Cu ^ 0x5BD1E995u);
        for (int i = 0; i < 64; i++)
            a[i] = game_util_wheel_chance_occurs(1, 7);
        rng_seed(&g_wheel_rng, 0x0F1E2D3Cu ^ 0x5BD1E995u);
        for (int i = 0; i < 64; i++)
            b[i] = game_util_wheel_chance_occurs(1, 7);
        int true_a = 0;
        for (int i = 0; i < 64; i++) {
            assert(a[i] == b[i]);
            true_a += a[i] ? 1 : 0;
        }
        assert(true_a > 0 && true_a < 64);
        printf("PASS 5: wheel 1-in-7 deterministic (%d/64 flip at fixed seed)\n", true_a);
    }

    /* ── 6. Oops All 6s doubling is preserved on the wheel stream ──────────
     * 3 Oops → num 8 > den 7 → always true; 0 Oops → genuine 1-in-7.
     * Uses real joker state (util_joker.c rides along in game_util.c). */
    {
        memset(&g_game_state.jokers, 0, sizeof(g_game_state.jokers));
        g_game_state.jokers.joker_count = 3;
        for (int i = 0; i < 3; i++)
            g_game_state.jokers.jokers[i].type = JOKER_TYPE_OOPS_ALL_6S;
        for (int i = 0; i < 16; i++)
            assert(game_util_wheel_chance_occurs(1, 7));
        memset(&g_game_state.jokers, 0, sizeof(g_game_state.jokers));
        int hits = 0;
        rng_seed(&g_wheel_rng, 0x0F1E2D3Cu ^ 0x5BD1E995u);
        for (int i = 0; i < 64; i++)
            hits += game_util_wheel_chance_occurs(1, 7) ? 1 : 0;
        assert(hits > 0 && hits < 64);
        printf("PASS 6: oops doubling intact (3x → always, 0x → %d/64)\n", hits);
    }

    /* ── 7. Wheel draws never advance the gameplay stream (THE decider) ────
     * The reference rolls pseudoseed('wheel'); the port must not consume
     * shared-stream draws per Wheel card, or every downstream roll shifts
     * vs the reference and seeded runs diverge. Interleave wheel rolls
     * between shared draws: the shared sequence must be bit-identical. */
    {
        int shared_plain[16], shared_mixed[16];
        rng_seed(&g_game_rng, 0xABCDEF01u);
        for (int i = 0; i < 16; i++)
            shared_plain[i] = game_util_rand(0, 999);
        rng_seed(&g_game_rng, 0xABCDEF01u);
        rng_seed(&g_wheel_rng, 0x0F1E2D3Cu ^ 0x5BD1E995u);
        for (int i = 0; i < 16; i++) {
            for (int w = 0; w < 5; w++)
                (void)game_util_wheel_chance_occurs(1, 7);
            shared_mixed[i] = game_util_rand(0, 999);
        }
        for (int i = 0; i < 16; i++)
            assert(shared_plain[i] == shared_mixed[i]);
        printf("PASS 7: 80 wheel rolls leave the shared stream bit-identical\n");
    }

    printf("OK: rng determinism tests passed\n");
    return 0;
}
