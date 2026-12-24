/* Unit tests for boss blind effects — 32 boss mechanics test coverage
 *
 * Tests:
 *   1. game_apply_boss_effect() — state-modifying bosses
 *   2. game_util_is_card_debuffed_by_boss() — card debuff logic
 *   3. game_util_get_boss_mult() — boss score multipliers
 *   4. game_util_pick_boss_blind() — boss selection per ante
 *   5. Chicot interaction
 *   6. State reset at round end
 *
 * Build: gcc -I../../src -DHOST_TEST test_boss_effects.c \
 *            ../../src/game.c ../../src/game_data.c ../../src/game_items.c \
 *            ../../src/game_util.c ../../src/game_state.c \
 *            ../../src/util_boss.c ../../src/util_joker.c ../../src/util_deck.c \
 *            ../../src/challenge.c ../../src/anim_track.c test_stubs.c \
 *            -o test_boss_effects
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"

/* ── Test helpers ─────────────────────────────────────────────────── */

/* Number of test card slots we need */
#define TEST_CARD_COUNT 20

static struct Card g_test_cards[TEST_CARD_COUNT];

static void reset_state(void) {
    memset(&g_game_state, 0, sizeof(g_game_state));
    memset(g_test_cards, 0, sizeof(g_test_cards));
    g_game_state.boss.current_boss = BOSS_TYPE_NONE;
    g_game_state.boss.boss_most_played_hand = GAME_POKER_HAND_HIGH_CARD;
    g_game_state.boss.boss_mouth_hand = -1;
    g_game_state.boss.boss_crimson_debuffed_joker = -1;
    g_game_state.boss.boss_eclipse_debuffed_1 = -1;
    g_game_state.boss.boss_eclipse_debuffed_2 = -1;
    g_game_state.run.base_hand_size = 8; // default hand size
    // Re-seed RNG deterministically for reproducibility
    rng_seed(&g_game_rng, 12345);
}

/* Helper: add a test card to full_deck and return its index */
static int add_card_to_full_deck(int rank, int suit, int enhancement, int edition, int seal, bool played_this_ante) {
    int idx = g_game_state.full_deck.card_count;
    assert(idx < TEST_CARD_COUNT);
    memset(&g_test_cards[idx], 0, sizeof(struct Card));
    g_test_cards[idx].rank = (uint8_t)rank;
    g_test_cards[idx].suit = (uint8_t)suit;
    g_test_cards[idx].enhancement = (uint8_t)enhancement;
    g_test_cards[idx].edition = (uint8_t)edition;
    g_test_cards[idx].seal = (uint8_t)seal;
    g_test_cards[idx].played_this_ante = played_this_ante;
    g_game_state.full_deck.cards[idx] = &g_test_cards[idx];
    g_game_state.full_deck.card_count++;
    return idx;
}

static void add_standard_deck_cards(void) {
    /* Add one card of each suit + one face card per suit */
    /* Hearts */
    add_card_to_full_deck(CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE, CARD_SEAL_NONE,
                          false);
    add_card_to_full_deck(CARD_RANK_KING, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE, CARD_SEAL_NONE,
                          false);
    /* Clubs */
    add_card_to_full_deck(CARD_RANK_2, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE, CARD_SEAL_NONE,
                          false);
    add_card_to_full_deck(CARD_RANK_QUEEN, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE, CARD_SEAL_NONE,
                          false);
    /* Diamonds */
    add_card_to_full_deck(CARD_RANK_3, CARD_SUIT_DIAMONDS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE, CARD_SEAL_NONE,
                          false);
    add_card_to_full_deck(CARD_RANK_JACK, CARD_SUIT_DIAMONDS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE, CARD_SEAL_NONE,
                          false);
    /* Spades */
    add_card_to_full_deck(CARD_RANK_4, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE, CARD_SEAL_NONE,
                          false);
    add_card_to_full_deck(CARD_RANK_5, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE, CARD_SEAL_NONE,
                          false);
    /* A stone card */
    add_card_to_full_deck(CARD_RANK_6, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_STONE, CARD_EDITION_BASE, CARD_SEAL_NONE,
                          false);
    /* A card played this ante (for Pillar) */
    add_card_to_full_deck(CARD_RANK_7, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE, CARD_SEAL_NONE,
                          true);
}

static void add_chicot_joker(void) {
    g_game_state.jokers.joker_count = 1;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_CHICOT;
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_BASE;
}

/* Declare functions we need (not all are in a header) */

/* =========================================================================
 * Section 1: game_apply_boss_effect()
 * ========================================================================= */

static void test_apply_boss_manacle(void) {
    reset_state();
    g_game_state.run.base_hand_size = 8;

    game_apply_boss_effect(BOSS_TYPE_THE_MANACLE);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_MANACLE);
    assert(g_game_state.run.base_hand_size == 7); // -1 hand size
    printf("  PASS: The Manacle reduces hand size from 8 to 7\n");
}

static void test_apply_boss_needle(void) {
    reset_state();
    game_apply_boss_effect(BOSS_TYPE_THE_NEEDLE);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_NEEDLE);
    /* The Needle doesn't modify state — only limits hands via game_util_can_play_hand */
    printf("  PASS: The Needle sets boss type (no direct state change)\n");
}

static void test_apply_boss_water(void) {
    reset_state();
    game_apply_boss_effect(BOSS_TYPE_THE_WATER);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_WATER);
    printf("  PASS: The Water sets boss type (discards=0 is set elsewhere)\n");
}

static void test_apply_boss_amber_acorn(void) {
    reset_state();

    /* Set up 3 jokers with distinct positions */
    g_game_state.jokers.joker_count = 3;
    for (int i = 0; i < 3; i++) {
        g_game_state.jokers.jokers[i].type = i;
        g_game_state.jokers.jokers[i].draw.x = (float)(i * 100);
        g_game_state.jokers.jokers[i].draw.y = 0;
        g_game_state.jokers.jokers[i].draw.initial_x = g_game_state.jokers.jokers[i].draw.x;
        g_game_state.jokers.jokers[i].draw.initial_y = g_game_state.jokers.jokers[i].draw.y;
        g_game_state.jokers.jokers[i].draw.white_factor = 0.0f;
    }

    game_apply_boss_effect(BOSS_TYPE_AMBER_ACORN);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_AMBER_ACORN);
    /* Jokers should be face-down (white_factor = 1.0) */
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        assert(g_game_state.jokers.jokers[i].draw.white_factor == 1.0f);
    }
    printf("  PASS: Amber Acorn shuffles jokers and sets face-down\n");
}

static void test_apply_boss_flint(void) {
    reset_state();
    game_apply_boss_effect(BOSS_TYPE_THE_FLINT);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_FLINT);
    /* The Flint halves chips and mult — that's a gameplay modifier
     * applied elsewhere (in scoring). Just verify boss is set. */
    printf("  PASS: The Flint sets boss type (half chips+mult applied elsewhere)\n");
}

static void test_apply_boss_verdant_leaf_debuffs_all(void) {
    reset_state();
    add_standard_deck_cards();

    /* Start with boss debuff active (boss_verdant_disabled = false) */
    game_apply_boss_effect(BOSS_TYPE_VERDANT_LEAF);

    /* All cards should be debuffed (Verdant Leaf debuffs EVERYTHING, including stone) */
    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        assert(g_game_state.full_deck.cards[i]->debuffed == true);
    }
    printf("  PASS: Verdant Leaf debuffs all cards (including stone)\n");
}

static void test_apply_boss_verdant_disabled_no_debuff(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    add_standard_deck_cards();

    game_apply_boss_effect(BOSS_TYPE_VERDANT_LEAF);
    /* Selling a Joker disables Verdant Leaf (Blind:disable) and clears debuffs. */
    game_util_disable_boss();

    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        assert(g_game_state.full_deck.cards[i]->debuffed == false);
    }
    printf("  PASS: Verdant Leaf disabled = no debuffs\n");
}

static void test_apply_boss_club_debuffs(void) {
    reset_state();
    add_standard_deck_cards();

    game_apply_boss_effect(BOSS_TYPE_THE_CLUB);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_CLUB);
    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        struct Card *c = g_game_state.full_deck.cards[i];
        bool is_club = (c->suit == CARD_SUIT_CLUBS && c->enhancement != CARD_ENHANCEMENT_STONE);
        bool is_stone = (c->enhancement == CARD_ENHANCEMENT_STONE);
        if (is_club) {
            assert(c->debuffed == true);
        } else if (is_stone) {
            assert(c->debuffed == false); // stone is immune
        } else {
            assert(c->debuffed == false);
        }
    }
    printf("  PASS: The Club debuffs Club cards (non-stone)\n");
}

static void test_apply_boss_goad_debuffs(void) {
    reset_state();
    add_standard_deck_cards();

    game_apply_boss_effect(BOSS_TYPE_THE_GOAD);

    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        struct Card *c = g_game_state.full_deck.cards[i];
        bool is_spade = (c->suit == CARD_SUIT_SPADES && c->enhancement != CARD_ENHANCEMENT_STONE);
        bool is_stone = (c->enhancement == CARD_ENHANCEMENT_STONE);
        if (is_spade) {
            assert(c->debuffed == true);
        } else if (is_stone) {
            assert(c->debuffed == false);
        } else {
            assert(c->debuffed == false);
        }
    }
    printf("  PASS: The Goad debuffs Spade cards\n");
}

static void test_apply_boss_head_debuffs(void) {
    reset_state();
    add_standard_deck_cards();

    game_apply_boss_effect(BOSS_TYPE_THE_HEAD);

    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        struct Card *c = g_game_state.full_deck.cards[i];
        bool is_heart = (c->suit == CARD_SUIT_HEARTS && c->enhancement != CARD_ENHANCEMENT_STONE);
        if (is_heart) {
            assert(c->debuffed == true);
        } else {
            assert(c->debuffed == false);
        }
    }
    printf("  PASS: The Head debuffs Heart cards\n");
}

static void test_apply_boss_window_debuffs(void) {
    reset_state();
    add_standard_deck_cards();

    game_apply_boss_effect(BOSS_TYPE_THE_WINDOW);

    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        struct Card *c = g_game_state.full_deck.cards[i];
        bool is_diamond = (c->suit == CARD_SUIT_DIAMONDS && c->enhancement != CARD_ENHANCEMENT_STONE);
        if (is_diamond) {
            assert(c->debuffed == true);
        } else {
            assert(c->debuffed == false);
        }
    }
    printf("  PASS: The Window debuffs Diamond cards\n");
}

static void test_apply_boss_plant_debuffs_face_cards(void) {
    reset_state();
    add_standard_deck_cards();

    game_apply_boss_effect(BOSS_TYPE_THE_PLANT);

    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        struct Card *c = g_game_state.full_deck.cards[i];
        bool is_face = (c->rank == CARD_RANK_JACK || c->rank == CARD_RANK_QUEEN || c->rank == CARD_RANK_KING);
        if (is_face) {
            assert(c->debuffed == true);
        } else {
            assert(c->debuffed == false);
        }
    }
    printf("  PASS: The Plant debuffs face cards\n");
}

static void test_apply_boss_pillar_debuffs_played(void) {
    reset_state();
    add_standard_deck_cards();

    game_apply_boss_effect(BOSS_TYPE_THE_PILLAR);

    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        struct Card *c = g_game_state.full_deck.cards[i];
        if (c->played_this_ante) {
            assert(c->debuffed == true);
        } else {
            assert(c->debuffed == false);
        }
    }
    printf("  PASS: The Pillar debuffs cards played this ante\n");
}

static void test_apply_boss_wall_sets_boss(void) {
    reset_state();
    game_apply_boss_effect(BOSS_TYPE_THE_WALL);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_WALL);
    printf("  PASS: The Wall sets boss type (scaling mult handled separately)\n");
}

static void test_apply_boss_psychic_sets_boss(void) {
    reset_state();
    game_apply_boss_effect(BOSS_TYPE_THE_PSYCHIC);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_PSYCHIC);
    printf("  PASS: The Psychic sets boss type (must-play-5 enforced elsewhere)\n");
}

static void test_apply_boss_violet_vessel_sets_boss(void) {
    reset_state();
    game_apply_boss_effect(BOSS_TYPE_VIOLET_VESSEL);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_VIOLET_VESSEL);
    printf("  PASS: Violet Vessel sets boss type (high mult handled separately)\n");
}

static void test_apply_boss_tooth_sets_boss(void) {
    reset_state();
    game_apply_boss_effect(BOSS_TYPE_THE_TOOTH);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_TOOTH);
    printf("  PASS: The Tooth sets boss type (per-card cost applied on play)\n");
}

static void test_apply_boss_ox_sets_boss(void) {
    reset_state();
    game_apply_boss_effect(BOSS_TYPE_THE_OX);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_OX);
    printf("  PASS: The Ox sets boss type (money loss on most-played hand)\n");
}

static void test_apply_boss_abyss_sets_boss(void) {
    reset_state();
    game_apply_boss_effect(BOSS_TYPE_ABYSS);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_ABYSS);
    printf("  PASS: The Abyss sets boss type (money cleared on play)\n");
}

static void test_apply_boss_eye_sets_boss(void) {
    reset_state();
    game_apply_boss_effect(BOSS_TYPE_THE_EYE);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_EYE);
    printf("  PASS: The Eye sets boss type (hand type tracking done via can_play)\n");
}

static void test_apply_boss_mouth_sets_boss(void) {
    reset_state();
    game_apply_boss_effect(BOSS_TYPE_THE_MOUTH);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_MOUTH);
    printf("  PASS: The Mouth sets boss type (required hand enforced elsewhere)\n");
}

static void test_apply_boss_hook_sets_boss(void) {
    reset_state();
    game_apply_boss_effect(BOSS_TYPE_THE_HOOK);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_HOOK);
    printf("  PASS: The Hook sets boss type (discard-after-play handled on press)\n");
}

static void test_apply_boss_arm_sets_boss(void) {
    reset_state();
    game_apply_boss_effect(BOSS_TYPE_THE_ARM);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_ARM);
    printf("  PASS: The Arm sets boss type (hand level reduction handled elsewhere)\n");
}

static void test_apply_boss_black_hole_debuffs_all(void) {
    reset_state();
    add_standard_deck_cards();

    game_apply_boss_effect(BOSS_TYPE_BLACK_HOLE);

    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        struct Card *c = g_game_state.full_deck.cards[i];
        bool is_stone = (c->enhancement == CARD_ENHANCEMENT_STONE);
        if (is_stone) {
            assert(c->debuffed == false); // stone is immune to Black Hole
        } else {
            assert(c->debuffed == true);
        }
    }
    printf("  PASS: Black Hole debuffs all non-stone cards\n");
}

static void test_apply_boss_gauntlet_sets_boss(void) {
    reset_state();
    game_apply_boss_effect(BOSS_TYPE_GAUNTLET);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_GAUNTLET);
    printf("  PASS: Gauntlet sets boss type (1 hand max 4 cards enforced elsewhere)\n");
}

/* =========================================================================
 * Section 2: game_util_is_card_debuffed_by_boss()
 * ========================================================================= */

static void test_debuff_suit_clubs(void) {
    reset_state();
    struct Card c;
    memset(&c, 0, sizeof(c));
    c.suit = CARD_SUIT_CLUBS;
    c.enhancement = CARD_ENHANCEMENT_NONE;

    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_THE_CLUB) == true);
    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_THE_GOAD) == false);
    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_THE_HEAD) == false);
    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_THE_WINDOW) == false);
    printf("  PASS: Card debuffed by matching suit boss (Clubs)\n");
}

static void test_debuff_suit_spades(void) {
    reset_state();
    struct Card c;
    memset(&c, 0, sizeof(c));
    c.suit = CARD_SUIT_SPADES;
    c.enhancement = CARD_ENHANCEMENT_NONE;

    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_THE_CLUB) == false);
    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_THE_GOAD) == true);
    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_THE_HEAD) == false);
    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_THE_WINDOW) == false);
    printf("  PASS: Card debuffed by matching suit boss (Spades)\n");
}

static void test_debuff_suit_hearts(void) {
    reset_state();
    struct Card c;
    memset(&c, 0, sizeof(c));
    c.suit = CARD_SUIT_HEARTS;
    c.enhancement = CARD_ENHANCEMENT_NONE;

    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_THE_HEAD) == true);
    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_THE_CLUB) == false);
    printf("  PASS: Card debuffed by matching suit boss (Hearts)\n");
}

static void test_debuff_suit_diamonds(void) {
    reset_state();
    struct Card c;
    memset(&c, 0, sizeof(c));
    c.suit = CARD_SUIT_DIAMONDS;
    c.enhancement = CARD_ENHANCEMENT_NONE;

    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_THE_WINDOW) == true);
    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_THE_CLUB) == false);
    printf("  PASS: Card debuffed by matching suit boss (Diamonds)\n");
}

static void test_debuff_suit_stone_immune(void) {
    reset_state();
    struct Card c;
    memset(&c, 0, sizeof(c));
    c.suit = CARD_SUIT_CLUBS;
    c.enhancement = CARD_ENHANCEMENT_STONE;

    /* Stone cards should be immune to suit debuffs */
    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_THE_CLUB) == false);
    printf("  PASS: Stone cards immune to suit debuffs\n");
}

static void test_debuff_plant_face_cards(void) {
    reset_state();
    struct Card face;
    memset(&face, 0, sizeof(face));
    face.rank = CARD_RANK_KING;

    struct Card nonface;
    memset(&nonface, 0, sizeof(nonface));
    nonface.rank = CARD_RANK_2;

    assert(game_util_is_card_debuffed_by_boss(&face, BOSS_TYPE_THE_PLANT) == true);
    assert(game_util_is_card_debuffed_by_boss(&nonface, BOSS_TYPE_THE_PLANT) == false);
    printf("  PASS: The Plant debuffs face cards only\n");
}

static void test_debuff_pillar_played_this_ante(void) {
    reset_state();
    struct Card played;
    memset(&played, 0, sizeof(played));
    played.played_this_ante = true;

    struct Card fresh;
    memset(&fresh, 0, sizeof(fresh));
    fresh.played_this_ante = false;

    assert(game_util_is_card_debuffed_by_boss(&played, BOSS_TYPE_THE_PILLAR) == true);
    assert(game_util_is_card_debuffed_by_boss(&fresh, BOSS_TYPE_THE_PILLAR) == false);
    printf("  PASS: The Pillar debuffs cards played this ante only\n");
}

static void test_debuff_verdant_leaf_all(void) {
    reset_state();
    g_game_state.boss.boss_verdant_disabled = false;

    struct Card c;
    memset(&c, 0, sizeof(c));
    c.enhancement = CARD_ENHANCEMENT_NONE;

    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_VERDANT_LEAF) == true);
    printf("  PASS: Verdant Leaf debuffs all cards\n");
}

static void test_debuff_verdant_leaf_disabled(void) {
    reset_state();
    g_game_state.boss.boss_verdant_disabled = true;

    struct Card c;
    memset(&c, 0, sizeof(c));

    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_VERDANT_LEAF) == false);
    printf("  PASS: Verdant Leaf disabled = no debuffs\n");
}

static void test_debuff_black_hole_non_stone(void) {
    reset_state();
    struct Card normal;
    memset(&normal, 0, sizeof(normal));
    normal.enhancement = CARD_ENHANCEMENT_NONE;

    struct Card stone;
    memset(&stone, 0, sizeof(stone));
    stone.enhancement = CARD_ENHANCEMENT_STONE;

    assert(game_util_is_card_debuffed_by_boss(&normal, BOSS_TYPE_BLACK_HOLE) == true);
    assert(game_util_is_card_debuffed_by_boss(&stone, BOSS_TYPE_BLACK_HOLE) == false);
    printf("  PASS: Black Hole debuffs non-stone cards\n");
}

static void test_debuff_null_card_returns_false(void) {
    reset_state();
    assert(game_util_is_card_debuffed_by_boss(NULL, BOSS_TYPE_THE_CLUB) == false);
    printf("  PASS: NULL card returns false for debuff check\n");
}

static void test_debuff_negative_boss_returns_false(void) {
    reset_state();
    struct Card c;
    memset(&c, 0, sizeof(c));
    assert(game_util_is_card_debuffed_by_boss(&c, -1) == false);
    printf("  PASS: Invalid boss type returns false for debuff check\n");
}

/* =========================================================================
 * Section 3: game_util_get_boss_mult()
 * ========================================================================= */

static void test_boss_mult_values(void) {
    reset_state();

    /* The Wall = 4.0x */
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_WALL) == 4.0);
    /* Violet Vessel = 6.0x */
    assert(game_util_get_boss_mult(BOSS_TYPE_VIOLET_VESSEL) == 6.0);
    /* Ultra Wall = 8.0x */
    assert(game_util_get_boss_mult(BOSS_TYPE_ULTRA_WALL) == 8.0);

    /* Most bosses are 2.0x */
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_FLINT) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_NEEDLE) == 1.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_WATER) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_MANACLE) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_PSYCHIC) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_CLUB) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_GOAD) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_HEAD) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_WINDOW) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_PLANT) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_PILLAR) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_HOOK) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_TOOTH) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_ARM) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_OX) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_SERPENT) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_EYE) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_MOUTH) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_CERULEAN_BELL) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_CRIMSON_HEART) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_AMBER_ACORN) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_VERDANT_LEAF) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_HOUSE) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_MARK) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_WHEEL) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_THE_FISH) == 2.0);

    /* Showdown bosses (except Ultra Wall which is 8.0) */
    assert(game_util_get_boss_mult(BOSS_TYPE_BLACK_HOLE) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_ECLIPSE) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_ABYSS) == 2.0);
    assert(game_util_get_boss_mult(BOSS_TYPE_GAUNTLET) == 2.0);

    printf("  PASS: All 33 boss mult values correct\n");
}

static void test_boss_mult_invalid_boss(void) {
    reset_state();
    assert(game_util_get_boss_mult(-1) == 2.0);
    assert(game_util_get_boss_mult(99) == 2.0);
    printf("  PASS: Invalid boss returns default 2.0 mult\n");
}

/* Check every boss has mult >= 1.0 and <= 8.0 */
static void test_boss_mult_range(void) {
    reset_state();
    for (int b = 0; b < BOSS_TYPE_COUNT; b++) {
        double mult = game_util_get_boss_mult(b);
        assert(mult >= 1.0);
        assert(mult <= 8.0);
    }
    printf("  PASS: All %d bosses have mult in range [1.0, 8.0]\n", BOSS_TYPE_COUNT);
}

/* =========================================================================
 * Section 4: game_util_pick_boss_blind()
 * ========================================================================= */

static bool is_regular_boss_type(int bt) {
    return bt >= 0 && bt < BOSS_TYPE_ULTRA_WALL && !game_util_is_showdown_boss(bt);
}

static void test_pick_boss_ante1(void) {
    reset_state();
    int boss = game_util_pick_boss_blind(1);
    assert(is_regular_boss_type(boss));
    /* Every min <= 1 boss is eligible; a min-2 boss must not appear. */
    for (int i = 0; i < 40; i++) {
        reset_state();
        boss = game_util_pick_boss_blind(1);
        assert(is_regular_boss_type(boss));
        assert(boss != BOSS_TYPE_THE_WALL && boss != BOSS_TYPE_THE_WATER && boss != BOSS_TYPE_THE_ARM &&
               boss != BOSS_TYPE_THE_HOUSE && boss != BOSS_TYPE_THE_FLINT && boss != BOSS_TYPE_THE_WHEEL &&
               boss != BOSS_TYPE_THE_MARK && boss != BOSS_TYPE_THE_FISH && boss != BOSS_TYPE_THE_MOUTH &&
               boss != BOSS_TYPE_THE_NEEDLE && boss != BOSS_TYPE_THE_TOOTH && boss != BOSS_TYPE_THE_EYE &&
               boss != BOSS_TYPE_THE_PLANT && boss != BOSS_TYPE_THE_SERPENT && boss != BOSS_TYPE_THE_OX);
    }
    printf("  PASS: Ante 1 picks only regular bosses with min <= 1 (got %s)\n", game_util_get_boss_name(boss));
}

static void test_pick_boss_ante8_showdown(void) {
    reset_state();
    for (int i = 0; i < 20; i++) {
        int boss = game_util_pick_boss_blind(8);
        assert(game_util_is_showdown_boss(boss));
    }
    reset_state();
    for (int i = 0; i < 20; i++) {
        int boss = game_util_pick_boss_blind(16);
        assert(game_util_is_showdown_boss(boss));
    }
    printf("  PASS: Ante 8 and 16 pick only the 5 reference Showdown bosses\n");
}

static void test_pick_boss_ante7_not_showdown(void) {
    reset_state();
    for (int i = 0; i < 30; i++) {
        int boss = game_util_pick_boss_blind(7);
        assert(is_regular_boss_type(boss));
    }
    for (int i = 0; i < 30; i++) {
        int boss = game_util_pick_boss_blind(9);
        assert(is_regular_boss_type(boss));
    }
    for (int i = 0; i < 30; i++) {
        int boss = game_util_pick_boss_blind(11);
        assert(is_regular_boss_type(boss));
    }
    printf("  PASS: Non-showdown antes never pick Showdown bosses (and endless regulars still appear)\n");
}

static void test_pick_boss_challenge_bans(void) {
    reset_state();
    g_game_state.modifiers.challenge_active = true;
    g_game_state.modifiers.challenge_bans[0].type = 2; // ban type 2 = blind
    g_game_state.modifiers.challenge_bans[0].id = BOSS_TYPE_THE_WALL;
    g_game_state.modifiers.challenge_bans[1].type = -1; // terminator
    for (int i = 0; i < 50; i++) {
        int boss = game_util_pick_boss_blind(2);
        assert(boss != BOSS_TYPE_THE_WALL);
        assert(boss >= 0);
    }
    printf("  PASS: Challenge mode bans The Wall from appearing\n");
}

static void test_pick_boss_not_challenge_shows_banned(void) {
    reset_state();
    g_game_state.modifiers.challenge_active = false;
    g_game_state.modifiers.challenge_bans[0].type = 2;
    g_game_state.modifiers.challenge_bans[0].id = BOSS_TYPE_THE_WALL;
    g_game_state.modifiers.challenge_bans[1].type = -1;
    bool found_wall = false;
    for (int i = 0; i < 100; i++) {
        if (game_util_pick_boss_blind(2) == BOSS_TYPE_THE_WALL) {
            found_wall = true;
            break;
        }
    }
    assert(found_wall == true);
    printf("  PASS: Non-challenge mode ignores blind bans (The Wall can appear)\n");
}

static void test_pick_boss_all_showdown_types_can_appear(void) {
    reset_state();
    bool found[BOSS_TYPE_COUNT] = {false};
    /* Reference avoidance picks every eligible boss before repeating. */
    for (int i = 0; i < 5; i++) {
        int boss = game_util_pick_boss_blind(8);
        assert(game_util_is_showdown_boss(boss));
        assert(!found[boss]);
        found[boss] = true;
        assert(g_game_state.boss_uses[boss] == 1);
    }
    assert(found[BOSS_TYPE_VIOLET_VESSEL] && found[BOSS_TYPE_CERULEAN_BELL] && found[BOSS_TYPE_CRIMSON_HEART] &&
           found[BOSS_TYPE_AMBER_ACORN] && found[BOSS_TYPE_VERDANT_LEAF]);
    /* 6th pick may repeat any of the five; none is preferred until all
     * count 1, and after one becomes 2 it is excluded from the next pick. */
    int repeat = game_util_pick_boss_blind(8);
    assert(found[repeat] && g_game_state.boss_uses[repeat] == 2);
    for (int i = 0; i < 4; i++) {
        int next = game_util_pick_boss_blind(8);
        assert(next != repeat);
        assert(g_game_state.boss_uses[next] == 2);
    }
    printf("  PASS: All 5 reference Showdown bosses appear at ante 8; fewest-used avoidance holds\n");
}

static void test_pick_boss_returns_fallback(void) {
    reset_state();
    g_game_state.modifiers.challenge_active = true;
    int ban_idx = 0;
    const int ante1_bosses[] = {BOSS_TYPE_THE_HOOK,    BOSS_TYPE_THE_CLUB,   BOSS_TYPE_THE_GOAD,
                                BOSS_TYPE_THE_HEAD,    BOSS_TYPE_THE_WINDOW, BOSS_TYPE_THE_PSYCHIC,
                                BOSS_TYPE_THE_MANACLE, BOSS_TYPE_THE_PILLAR};
    for (int i = 0; i < (int)(sizeof(ante1_bosses) / sizeof(ante1_bosses[0])); i++) {
        g_game_state.modifiers.challenge_bans[ban_idx].type = 2;
        g_game_state.modifiers.challenge_bans[ban_idx].id = ante1_bosses[i];
        ban_idx++;
    }
    g_game_state.modifiers.challenge_bans[ban_idx].type = -1;
    int boss = game_util_pick_boss_blind(1);
    assert(boss == BOSS_TYPE_THE_WALL);
    printf("  PASS: Boss pick returns The Wall as fallback when no bosses available\n");
}

static void test_pick_boss_ante8_all_banned(void) {
    reset_state();
    g_game_state.modifiers.challenge_active = true;
    const int showdowns[] = {BOSS_TYPE_VIOLET_VESSEL, BOSS_TYPE_CERULEAN_BELL, BOSS_TYPE_CRIMSON_HEART,
                             BOSS_TYPE_AMBER_ACORN, BOSS_TYPE_VERDANT_LEAF};
    int ban_idx = 0;
    for (int i = 0; i < 5; i++) {
        g_game_state.modifiers.challenge_bans[ban_idx].type = 2;
        g_game_state.modifiers.challenge_bans[ban_idx].id = showdowns[i];
        ban_idx++;
    }
    g_game_state.modifiers.challenge_bans[ban_idx].type = -1;
    int boss = game_util_pick_boss_blind(8);
    assert(boss == BOSS_TYPE_THE_WALL);
    printf("  PASS: Ante-8 all-showdowns-banned returns The Wall (no div-by-zero)\n");
}

static void test_pick_boss_custom_never_selected(void) {
    reset_state();
    for (int ante = 1; ante <= 32; ante++) {
        for (int i = 0; i < 12; i++) {
            int boss = game_util_pick_boss_blind(ante);
            assert(!(boss >= BOSS_TYPE_ULTRA_WALL && boss <= BOSS_TYPE_GAUNTLET));
        }
    }
    printf("  PASS: Port-only custom boss types 28-32 never enter the reference pool\n");
}

static void test_boss_rewards_and_effective_mult(void) {
    reset_state();
    const int showdowns[] = {BOSS_TYPE_VIOLET_VESSEL, BOSS_TYPE_CERULEAN_BELL, BOSS_TYPE_CRIMSON_HEART,
                             BOSS_TYPE_AMBER_ACORN, BOSS_TYPE_VERDANT_LEAF};
    for (int i = 0; i < 5; i++) {
        assert(game_util_is_showdown_boss(showdowns[i]));
        assert(game_util_get_boss_reward(showdowns[i]) == 8);
    }
    for (int b = 0; b < BOSS_TYPE_ULTRA_WALL; b++) {
        if (game_util_is_showdown_boss(b))
            continue;
        assert(game_util_get_boss_reward(b) == 5);
    }
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_WALL;
    g_game_state.boss_disabled = false;
    assert(game_util_get_effective_boss_mult(BOSS_TYPE_THE_WALL) == 4.0);
    g_game_state.boss_disabled = true;
    assert(game_util_get_effective_boss_mult(BOSS_TYPE_THE_WALL) == 2.0);
    assert(game_util_get_effective_boss_mult(BOSS_TYPE_VIOLET_VESSEL) == 2.0);
    assert(game_util_get_effective_boss_mult(BOSS_TYPE_THE_NEEDLE) == 1.0);
    assert(game_util_get_effective_boss_mult(BOSS_TYPE_THE_CLUB) == 2.0);
    g_game_state.boss_disabled = false;
    g_game_state.boss.current_boss = BOSS_TYPE_VIOLET_VESSEL;
    assert(game_get_current_blind_score() == game_get_ante_base_score() * 6.0);
    g_game_state.boss_disabled = true;
    assert(game_get_current_blind_score() == game_get_ante_base_score() * 2.0);
    g_game_state.boss.current_boss = BOSS_TYPE_THE_NEEDLE;
    assert(game_get_current_blind_score() == game_get_ante_base_score() * 1.0);
    printf("  PASS: Showdown rewards $8 vs $5 and disabled effective mults (Wall/Vessel 2x, Needle 1x)\n");
}

/* =========================================================================
 * Section 5: Chicot interaction
 * ========================================================================= */

static void test_chicot_disables_card_debuff(void) {
    reset_state();
    add_chicot_joker();

    struct Card c;
    memset(&c, 0, sizeof(c));
    c.suit = CARD_SUIT_CLUBS;
    c.rank = CARD_RANK_KING;

    /* With Chicot, all debuffs should be disabled */
    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_THE_CLUB) == false);
    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_THE_PLANT) == false);
    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_VERDANT_LEAF) == false);
    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_BLACK_HOLE) == false);
    assert(game_util_is_card_debuffed_by_boss(&c, BOSS_TYPE_THE_PILLAR) == false);
    printf("  PASS: Chicot disables all card debuffs from bosses\n");
}

static void test_chicot_disables_press_play_boss_effects(void) {
    reset_state();
    add_chicot_joker();

    /* Set up cards and some wealth for Tooth test */
    g_game_state.economy.wealth = 50;
    add_standard_deck_cards();

    /* Set up some played cards (for Tooth cost) */
    g_game_state.played_hand.card_count = 2;
    g_game_state.played_hand.cards[0] = &g_test_cards[0];
    g_game_state.played_hand.cards[0]->selected = true;
    g_game_state.played_hand.cards[1] = &g_test_cards[1];
    g_game_state.played_hand.cards[1]->selected = true;

    g_game_state.boss.current_boss = BOSS_TYPE_THE_TOOTH;

    /* This should be a no-op with Chicot */
    game_util_press_play_boss_effects();

    /* Wealth should NOT have been reduced (Chicot blocks The Tooth) */
    assert(g_game_state.economy.wealth == 50);
    assert(g_game_state.boss.boss_triggered == false);
    printf("  PASS: Chicot disables press-play boss effects (The Tooth doesn't cost money)\n");
}

static void test_chicot_disables_drawn_to_hand_boss_effects(void) {
    reset_state();
    add_chicot_joker();

    g_game_state.boss.current_boss = BOSS_TYPE_THE_MARK;
    g_game_state.hand.card_count = 3;
    /* Set up a king in hand */
    memset(&g_test_cards[0], 0, sizeof(struct Card));
    g_test_cards[0].rank = CARD_RANK_KING;
    g_test_cards[0].facing = false;
    g_game_state.hand.cards[0] = &g_test_cards[0];
    g_game_state.hand.cards[1] = &g_test_cards[1];
    g_game_state.hand.cards[2] = &g_test_cards[2];

    game_util_drawn_to_hand_boss_effects();

    /* Face card should NOT be set face-down (Chicot blocks The Mark) */
    assert(g_test_cards[0].facing == false);
    /* #1596: the face-down rule moved to the draw (Blind:stay_flipped,
       blind.lua:605-622) — the same joker must veto it there too, or a Chicot
       run would still deal The Mark's face cards face-down. */
    assert(game_util_stay_flipped(&g_test_cards[0]) == false);
    printf("  PASS: Chicot disables drawn-to-hand boss effects (The Mark doesn't flip)\n");
}

/* #1596: Blind:stay_flipped — the per-card face-down rule, asked as each card is
   drawn into the hand. Each case below fails on a rule that is asked of the
   whole hand instead of the card, or that ignores the reference's extra term. */
static void test_stay_flipped_rules(void) {
    struct Card face, low;
    memset(&face, 0, sizeof(face));
    memset(&low, 0, sizeof(low));
    face.rank = CARD_RANK_KING;
    low.rank = CARD_RANK_7;

    /* No boss blind: nothing stays flipped */
    reset_state();
    assert(game_util_stay_flipped(&face) == false);
    assert(game_util_stay_flipped(&low) == false);

    /* The House: the first hand, and only while no discard has been used
       (blind.lua:611 — the port's old loop ignored the discard term) */
    reset_state();
    g_game_state.boss.current_boss = BOSS_TYPE_THE_HOUSE;
    g_game_state.run.blind = GAME_BLIND_BOSS; /* #2754: the ability's own blind */
    assert(game_util_stay_flipped(&face) == true);
    g_game_state.run.discards_used_in_round = 1;
    assert(game_util_stay_flipped(&face) == false);
    g_game_state.run.discards_used_in_round = 0;
    g_game_state.run.hands_played_in_round = 1;
    assert(game_util_stay_flipped(&face) == false);

    /* The Mark: face cards only, and per card */
    reset_state();
    g_game_state.boss.current_boss = BOSS_TYPE_THE_MARK;
    g_game_state.run.blind = GAME_BLIND_BOSS; /* #2754: the ability's own blind */
    assert(game_util_stay_flipped(&face) == true);
    assert(game_util_stay_flipped(&low) == false);
    assert(game_util_stay_flipped(NULL) == false); /* no deref of nothing */

    /* The Fish: only while armed for this draw */
    reset_state();
    g_game_state.boss.current_boss = BOSS_TYPE_THE_FISH;
    g_game_state.run.blind = GAME_BLIND_BOSS; /* #2754: the ability's own blind */
    assert(game_util_stay_flipped(&face) == false);
    g_game_state.boss.boss_fish_prepped = true;
    assert(game_util_stay_flipped(&face) == true);
    assert(game_util_stay_flipped(&low) == true);

    /* The Wheel: a 1-in-7 roll per drawn card — it must vary between calls, and
       a card it kept down must not be re-decided by a second roll */
    reset_state();
    g_game_state.boss.current_boss = BOSS_TYPE_THE_WHEEL;
    g_game_state.run.blind = GAME_BLIND_BOSS; /* #2754: the ability's own blind */
    int kept = 0;
    for (int i = 0; i < 210; i++)
        if (game_util_stay_flipped(&face))
            kept++;
    assert(kept > 0 && kept < 210);

    /* Chicot disables it */
    reset_state();
    add_chicot_joker();
    g_game_state.boss.current_boss = BOSS_TYPE_THE_MARK;
    g_game_state.run.blind = GAME_BLIND_BOSS; /* #2754: the ability's own blind */
    assert(game_util_stay_flipped(&face) == false);

    printf("  PASS: stay_flipped — House (discard term), Mark, Fish, Wheel, Chicot\n");
}

static void test_chicot_disables_reset_boss_round_state_early_exit(void) {
    reset_state();
    add_chicot_joker();

    g_game_state.boss.current_boss = BOSS_TYPE_THE_EYE;
    g_game_state.boss.boss_eyes_used[GAME_POKER_HAND_PAIR] = true;

    game_util_reset_boss_round_state();

    /* With Chicot, reset should have returned early — eyes_used should still be set */
    assert(g_game_state.boss.boss_eyes_used[GAME_POKER_HAND_PAIR] == true);
    printf("  PASS: Chicot causes boss round state reset to return early\n");
}

static void test_chicot_apply_boss_effect_still_sets_boss(void) {
    reset_state();
    add_chicot_joker();
    g_game_state.run.base_hand_size = 8;

    /* Chicot should NOT prevent the boss effect from being applied
     * (the boss type is still set, cards may still get debuff flags
     * applied via game_apply_boss_effect which doesn't check for Chicot).
     * But cards should NOT be debuffed because game_util_is_card_debuffed_by_boss
     * checks for Chicot. */
    add_standard_deck_cards();
    game_apply_boss_effect(BOSS_TYPE_THE_CLUB);

    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_CLUB);

    /* Cards should NOT be debuffed — Chicot returns false from the debuff check */
    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        assert(g_game_state.full_deck.cards[i]->debuffed == false);
    }
    printf("  PASS: With Chicot, apply_boss_effect sets boss but cards remain non-debuffed\n");
}

/* =========================================================================
 * Section 6: State reset at round end
 * ========================================================================= */

static void test_clear_boss_effects_manacle_reverses(void) {
    reset_state();
    g_game_state.run.base_hand_size = 8;
    game_apply_boss_effect(BOSS_TYPE_THE_MANACLE);
    assert(g_game_state.run.base_hand_size == 7);

    game_clear_boss_effects();

    /* Hand size should be restored */
    assert(g_game_state.run.base_hand_size == 8);
    assert(g_game_state.boss.current_boss == BOSS_TYPE_NONE);
    printf("  PASS: game_clear_boss_effects reverses The Manacle hand size reduction\n");
}

static void test_clear_boss_effects_resets_all_state(void) {
    reset_state();
    g_game_state.boss.current_boss = BOSS_TYPE_THE_EYE;
    g_game_state.boss.boss_triggered = true;
    g_game_state.boss.boss_last_hand_played = GAME_POKER_HAND_PAIR;
    g_game_state.boss.boss_mouth_hand = GAME_POKER_HAND_FLUSH;
    g_game_state.boss.boss_verdant_disabled = true;
    g_game_state.boss.boss_crimson_prepped = true;
    g_game_state.boss.boss_eclipse_prepped = true;
    g_game_state.boss.boss_fish_prepped = true;

    game_clear_boss_effects();

    assert(g_game_state.boss.current_boss == BOSS_TYPE_NONE);
    assert(g_game_state.boss.boss_triggered == false);
    assert(g_game_state.boss.boss_last_hand_played == GAME_POKER_HAND_NONE);
    assert(g_game_state.boss.boss_mouth_hand == -1);
    assert(g_game_state.boss.boss_verdant_disabled == false);
    assert(g_game_state.boss.boss_crimson_prepped == false);
    assert(g_game_state.boss.boss_eclipse_prepped == false);
    assert(g_game_state.boss.boss_fish_prepped == false);
    printf("  PASS: game_clear_boss_effects resets all boss state\n");
}

static void test_clear_boss_effects_crimson_restores_joker(void) {
    reset_state();

    g_game_state.jokers.joker_count = 2;
    g_game_state.jokers.jokers[0].draw.white_factor = 1.0f;
    g_game_state.jokers.jokers[1].draw.white_factor = 0.0f;
    g_game_state.boss.current_boss = BOSS_TYPE_CRIMSON_HEART;
    g_game_state.boss.boss_crimson_debuffed_joker = 0;

    game_clear_boss_effects();

    /* Crimson debuffed joker should be restored (white_factor = 0.0) */
    assert(g_game_state.jokers.jokers[0].draw.white_factor == 0.0f);
    assert(g_game_state.boss.boss_crimson_debuffed_joker == -1);
    printf("  PASS: game_clear_boss_effects restores Crimson Heart debuffed joker\n");
}

static void test_clear_boss_effects_eclipse_restores_jokers(void) {
    reset_state();

    g_game_state.jokers.joker_count = 3;
    g_game_state.jokers.jokers[0].draw.white_factor = 1.0f;
    g_game_state.jokers.jokers[1].draw.white_factor = 0.0f;
    g_game_state.jokers.jokers[2].draw.white_factor = 1.0f;
    g_game_state.boss.current_boss = BOSS_TYPE_ECLIPSE;
    g_game_state.boss.boss_eclipse_debuffed_1 = 0;
    g_game_state.boss.boss_eclipse_debuffed_2 = 2;

    game_clear_boss_effects();

    /* Eclipse debuffed jokers should be restored */
    assert(g_game_state.jokers.jokers[0].draw.white_factor == 0.0f);
    assert(g_game_state.jokers.jokers[2].draw.white_factor == 0.0f);
    assert(g_game_state.boss.boss_eclipse_debuffed_1 == -1);
    assert(g_game_state.boss.boss_eclipse_debuffed_2 == -1);
    printf("  PASS: game_clear_boss_effects restores Eclipse debuffed jokers\n");
}

static void test_clear_boss_effects_amber_acorn_restores_jokers(void) {
    reset_state();

    g_game_state.jokers.joker_count = 2;
    g_game_state.jokers.jokers[0].draw.white_factor = 1.0f;
    g_game_state.jokers.jokers[1].draw.white_factor = 1.0f;
    g_game_state.boss.current_boss = BOSS_TYPE_AMBER_ACORN;

    game_clear_boss_effects();

    /* Amber Acorn face-down jokers should be restored (white_factor = 0.0) */
    assert(g_game_state.jokers.jokers[0].draw.white_factor == 0.0f);
    assert(g_game_state.jokers.jokers[1].draw.white_factor == 0.0f);
    printf("  PASS: game_clear_boss_effects restores Amber Acorn face-down jokers\n");
}

static void test_clear_boss_effects_resets_debuffed_flags(void) {
    reset_state();
    add_standard_deck_cards();

    game_apply_boss_effect(BOSS_TYPE_THE_CLUB);
    /* Verify cards are debuffed */
    bool any_debuffed = false;
    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        if (g_game_state.full_deck.cards[i]->debuffed)
            any_debuffed = true;
    }
    assert(any_debuffed);

    game_clear_boss_effects();

    /* All cards should have debuffed = false */
    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        assert(g_game_state.full_deck.cards[i]->debuffed == false);
    }
    printf("  PASS: game_clear_boss_effects clears all card debuffed flags\n");
}

static void test_reset_boss_round_state_clears_eyes(void) {
    reset_state();

    g_game_state.boss.current_boss = BOSS_TYPE_THE_EYE;
    g_game_state.boss.boss_eyes_used[GAME_POKER_HAND_PAIR] = true;
    g_game_state.boss.boss_eyes_used[GAME_POKER_HAND_FLUSH] = true;
    g_game_state.boss.boss_mouth_hand = GAME_POKER_HAND_FLUSH;

    game_util_reset_boss_round_state();

    /* Eye tracking should be cleared */
    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++) {
        assert(g_game_state.boss.boss_eyes_used[i] == false);
    }
    assert(g_game_state.boss.boss_mouth_hand == -1);
    printf("  PASS: game_util_reset_boss_round_state clears Eye tracking\n");
}

static void test_reset_boss_round_state_crimson_restores_joker(void) {
    reset_state();

    g_game_state.jokers.joker_count = 1;
    g_game_state.jokers.jokers[0].draw.white_factor = 1.0f;
    g_game_state.boss.current_boss = BOSS_TYPE_CRIMSON_HEART;
    g_game_state.boss.boss_crimson_debuffed_joker = 0;

    game_util_reset_boss_round_state();

    /* Crimson debuffed joker restored (white_factor = 0.0) */
    assert(g_game_state.jokers.jokers[0].draw.white_factor == 0.0f);
    assert(g_game_state.boss.boss_crimson_debuffed_joker == -1);
    printf("  PASS: game_util_reset_boss_round_state restores Crimson joker\n");
}

static void test_reset_boss_round_state_eclipse_restores_jokers(void) {
    reset_state();

    g_game_state.jokers.joker_count = 2;
    g_game_state.jokers.jokers[0].draw.white_factor = 1.0f;
    g_game_state.jokers.jokers[1].draw.white_factor = 1.0f;
    g_game_state.boss.current_boss = BOSS_TYPE_ECLIPSE;
    g_game_state.boss.boss_eclipse_debuffed_1 = 0;
    g_game_state.boss.boss_eclipse_debuffed_2 = 1;

    game_util_reset_boss_round_state();

    /* Eclipse debuffed jokers restored */
    assert(g_game_state.jokers.jokers[0].draw.white_factor == 0.0f);
    assert(g_game_state.jokers.jokers[1].draw.white_factor == 0.0f);
    assert(g_game_state.boss.boss_eclipse_debuffed_1 == -1);
    assert(g_game_state.boss.boss_eclipse_debuffed_2 == -1);
    printf("  PASS: game_util_reset_boss_round_state restores Eclipse jokers\n");
}

static void test_reset_boss_round_state_prep_flags_cleared(void) {
    reset_state();

    g_game_state.boss.current_boss = BOSS_TYPE_CRIMSON_HEART;
    g_game_state.boss.boss_crimson_prepped = true;
    g_game_state.boss.boss_eclipse_prepped = true;

    game_util_reset_boss_round_state();

    assert(g_game_state.boss.boss_crimson_prepped == false);
    assert(g_game_state.boss.boss_eclipse_prepped == false);
    printf("  PASS: game_util_reset_boss_round_state clears prep flags\n");
}

/* =========================================================================
 * #2933: reference boss parity regressions
 * ========================================================================= */

static void test_boss_needle_water_manacle_apply_and_disable(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.run.total_hands = 4;
    g_game_state.scoring.current_hands = 4;
    game_apply_boss_effect(BOSS_TYPE_THE_NEEDLE);
    assert(g_game_state.scoring.current_hands == 1);
    assert(g_game_state.boss_needle_hands_saved == 3);
    game_util_disable_boss();
    assert(g_game_state.scoring.current_hands == 4);
    assert(g_game_state.boss_disabled);

    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.scoring.current_discards = 4;
    game_apply_boss_effect(BOSS_TYPE_THE_WATER);
    assert(g_game_state.scoring.current_discards == 0);
    assert(g_game_state.boss_water_discards_saved == 4);
    game_util_disable_boss();
    assert(g_game_state.scoring.current_discards == 4);

    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    memset(g_test_cards, 0, sizeof(g_test_cards));
    g_game_state.current_deck.card_count = 3;
    for (int i = 0; i < 3; i++)
        g_game_state.current_deck.cards[i] = &g_test_cards[i];
    game_apply_boss_effect(BOSS_TYPE_THE_MANACLE);
    assert(g_game_state.run.base_hand_size == 7);
    game_util_disable_boss();
    assert(g_game_state.run.base_hand_size == 8);
    assert(g_game_state.hand.card_count == 1); /* draw 1 on Manacle disable */
    assert(g_game_state.current_deck.card_count == 2);
    printf("  PASS: Needle/Water/Manacle apply and Blind:disable restores (Manacle draws 1)\n");
}

static void test_boss_disable_clears_debuffs_and_flags(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    add_standard_deck_cards();
    g_game_state.jokers.joker_count = 1;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_JOKER;
    g_game_state.jokers.jokers[0].draw.white_factor = 1.0f;
    game_apply_boss_effect(BOSS_TYPE_THE_CLUB);
    g_test_cards[0].facing = true;
    game_util_disable_boss();
    assert(g_game_state.boss_disabled);
    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_CLUB);
    assert(g_game_state.jokers.jokers[0].draw.white_factor == 0.0f);
    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        assert(!g_game_state.full_deck.cards[i]->debuffed);
        assert(!g_game_state.full_deck.cards[i]->facing);
    }
    assert(!game_util_is_card_debuffed_by_boss(&g_test_cards[0], BOSS_TYPE_THE_CLUB));
    printf("  PASS: Blind:disable clears debuffs, forced selection, face-down cards and Joker flip\n");
}

static void test_boss_amber_acorn_single_joker_flips(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.jokers.joker_count = 1;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_JOKER;
    g_game_state.jokers.jokers[0].draw.white_factor = 0.0f;
    game_apply_boss_effect(BOSS_TYPE_AMBER_ACORN);
    assert(g_game_state.jokers.jokers[0].draw.white_factor == 1.0f);
    printf("  PASS: Amber Acorn flips a single Joker face down (no shuffle needed)\n");
}

static void test_boss_chicot_at_apply_disables_and_restores(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.run.base_hand_size = 8;
    add_chicot_joker();
    game_apply_boss_effect(BOSS_TYPE_THE_MANACLE);
    assert(g_game_state.run.base_hand_size == 8); /* -1 then disable restores +1 */
    assert(g_game_state.boss_disabled);
    assert(game_util_boss_is_disabled());
    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_MANACLE);

    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_WALL;
    add_chicot_joker();
    assert(game_get_current_blind_score() == game_get_ante_base_score() * 2.0);
    g_game_state.boss.current_boss = BOSS_TYPE_THE_NEEDLE;
    assert(game_get_current_blind_score() == game_get_ante_base_score() * 1.0);
    printf("  PASS: Chicot at setting_blind disables (Manacle restored; Wall 2x, Needle 1x)\n");
}

static void test_boss_verdant_leaf_sell_disables(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    add_standard_deck_cards();
    g_game_state.jokers.joker_count = 1;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_JOKER;
    g_game_state.ui_anim.highlighted_item = 0;
    game_apply_boss_effect(BOSS_TYPE_VERDANT_LEAF);
    for (int i = 0; i < g_game_state.full_deck.card_count; i++)
        assert(g_game_state.full_deck.cards[i]->debuffed);
    game_sell_joker();
    assert(g_game_state.boss_disabled);
    assert(g_game_state.boss.boss_verdant_disabled);
    for (int i = 0; i < g_game_state.full_deck.card_count; i++)
        assert(!g_game_state.full_deck.cards[i]->debuffed);
    printf("  PASS: selling a Joker disables Verdant Leaf and releases all card debuffs\n");
}

static void test_boss_crimson_heart_selection_and_prep(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.jokers.joker_count = 2;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_JOKER;
    g_game_state.jokers.jokers[1].type = JOKER_TYPE_GREEDY_JOKER;
    game_apply_boss_effect(BOSS_TYPE_CRIMSON_HEART);
    assert(g_game_state.boss.boss_crimson_prepped);
    game_util_drawn_to_hand_boss_effects();
    int first = g_game_state.boss.boss_crimson_debuffed_joker;
    assert(first == 0 || first == 1);
    assert(!g_game_state.boss.boss_crimson_prepped);
    assert(g_game_state.jokers.jokers[first].draw.white_factor == 1.0f);
    assert(game_util_is_joker_debuffed(&g_game_state.boss, first));
    assert(!game_util_is_joker_debuffed(&g_game_state.boss, 1 - first));

    /* A second draw without press_play leaves the disabled Joker alone. */
    game_util_drawn_to_hand_boss_effects();
    assert(g_game_state.boss.boss_crimson_debuffed_joker == first);

    /* After a played hand, the next draw disables a different Joker when >=2. */
    game_util_press_play_boss_effects();
    assert(g_game_state.boss.boss_crimson_prepped);
    game_util_drawn_to_hand_boss_effects();
    int second = g_game_state.boss.boss_crimson_debuffed_joker;
    assert(second == 1 - first); /* excludes the currently debuffed Joker */
    assert(g_game_state.jokers.jokers[first].draw.white_factor == 0.0f);
    assert(g_game_state.jokers.jokers[second].draw.white_factor == 1.0f);

    /* One Joker: always that Joker. */
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.jokers.joker_count = 1;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_JOKER;
    game_apply_boss_effect(BOSS_TYPE_CRIMSON_HEART);
    game_util_drawn_to_hand_boss_effects();
    assert(g_game_state.boss.boss_crimson_debuffed_joker == 0);
    game_util_press_play_boss_effects();
    game_util_drawn_to_hand_boss_effects();
    assert(g_game_state.boss.boss_crimson_debuffed_joker == 0);

    /* Crimson-disabled Juggler loses its +1 hand size (set_debuff ->
       remove_from_deck reverses add_to_deck's static modifier). */
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.jokers.joker_count = 2;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_JUGGLER;
    g_game_state.jokers.jokers[1].type = JOKER_TYPE_JOKER;
    g_game_state.run.base_hand_size = 8;
    g_game_state.boss.current_boss = BOSS_TYPE_CRIMSON_HEART;
    g_game_state.boss.boss_crimson_debuffed_joker = 0;
    assert(game_util_get_hand_size() == 8); /* Juggler disabled */
    g_game_state.boss.boss_crimson_debuffed_joker = 1;
    assert(game_util_get_hand_size() == 9); /* Juggler active */
    printf("  PASS: Crimson Heart preps first hand, excludes prior Joker, and disables static Joker modifiers\n");
}

static void test_boss_cerulean_bell_forced_card(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_CERULEAN_BELL;
    memset(g_test_cards, 0, sizeof(g_test_cards));
    g_game_state.hand.card_count = 4;
    for (int i = 0; i < 4; i++) {
        g_test_cards[i].rank = (uint8_t)(CARD_RANK_2 + i);
        g_test_cards[i].suit = CARD_SUIT_CLUBS;
        g_game_state.hand.cards[i] = &g_test_cards[i];
    }
    g_test_cards[0].selected = true;
    g_game_state.scoring.selected_cards_count = 1;

    game_util_drawn_to_hand_boss_effects();
    int forced_count = 0, forced_idx = -1, selected = 0;
    for (int i = 0; i < 4; i++) {
        if (g_test_cards[i].forced_selection) {
            forced_count++;
            forced_idx = i;
        }
        if (g_test_cards[i].selected)
            selected++;
    }
    assert(forced_count == 1);
    assert(selected == 1);
    assert(g_test_cards[forced_idx].selected);
    assert(g_game_state.scoring.selected_cards_count == 1);
    assert(g_game_state.scoring.current_poker_hand == GAME_POKER_HAND_HIGH_CARD);

    /* Already forced: a later draw does not re-pick. */
    game_util_drawn_to_hand_boss_effects();
    for (int i = 0; i < 4; i++)
        assert(g_test_cards[i].forced_selection == (i == forced_idx));

    /* Blind:disable clears forced_selection. */
    game_util_disable_boss();
    for (int i = 0; i < 4; i++)
        assert(!g_test_cards[i].forced_selection);
    printf("  PASS: Cerulean Bell force-selects one random card, unhighlights, and disable clears it\n");
}

static void test_boss_hook_discards_two_unselected(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_HOOK;
    memset(g_test_cards, 0, sizeof(g_test_cards));
    g_game_state.hand.card_count = 5;
    for (int i = 0; i < 5; i++) {
        g_test_cards[i].rank = (uint8_t)(CARD_RANK_2 + i);
        g_test_cards[i].suit = CARD_SUIT_HEARTS;
        g_game_state.hand.cards[i] = &g_test_cards[i];
    }
    g_test_cards[0].selected = true;
    g_test_cards[1].selected = true;
    g_game_state.scoring.selected_cards_count = 2;
    g_game_state.scoring.current_discards = 3;

    game_util_press_play_boss_effects();
    assert(g_game_state.hand.card_count == 3);
    assert(g_test_cards[0].selected && g_test_cards[1].selected);
    int selected_present = 0, held = 0;
    for (int i = 0; i < g_game_state.hand.card_count; i++) {
        struct Card *c = g_game_state.hand.cards[i];
        if (c == &g_test_cards[0] || c == &g_test_cards[1])
            selected_present++;
        else
            held++;
    }
    assert(selected_present == 2); /* played cards stay in hand until moved */
    assert(held == 1);             /* 3 unselected - 2 discarded */
    assert(g_game_state.stats.cards_discarded == 2);
    assert(g_game_state.scoring.current_discards == 3); /* hook discard spends none */
    printf("  PASS: The Hook discards 2 random held cards, leaves played cards and discard count\n");
}

static void test_boss_tooth_charges_played_cards_and_debt(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_TOOTH;
    memset(g_test_cards, 0, sizeof(g_test_cards));
    g_game_state.hand.card_count = 3;
    for (int i = 0; i < 3; i++) {
        g_game_state.hand.cards[i] = &g_test_cards[i];
        g_test_cards[i].selected = true;
    }
    g_game_state.economy.wealth = 2;
    game_util_press_play_boss_effects();
    assert(g_game_state.economy.wealth == -1); /* $1 per played card, no $0 floor */

    g_game_state.economy.wealth = 10;
    g_game_state.hand.cards[0]->selected = false;
    game_util_press_play_boss_effects();
    assert(g_game_state.economy.wealth == 8); /* 2 played cards */
    printf("  PASS: The Tooth charges $1 per played card with no $0 floor\n");
}

static void test_boss_arm_ox_eye_mouth_score_start(void) {
    /* The Eye records the played hand when the hand is played, not END_ROUND. */
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_EYE;
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_PAIR;
    game_util_apply_hand_start_boss_effects();
    assert(g_game_state.boss.boss_eyes_used[GAME_POKER_HAND_PAIR]);
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_PAIR;
    g_game_state.scoring.selected_cards_count = 2;
    assert(!game_util_can_play_hand());
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_FLUSH;
    assert(game_util_can_play_hand());

    /* The Mouth locks the first played hand type after play. */
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_MOUTH;
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_PAIR;
    game_util_apply_hand_start_boss_effects();
    assert(g_game_state.boss.boss_mouth_hand == GAME_POKER_HAND_PAIR);
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_FLUSH;
    g_game_state.scoring.selected_cards_count = 5;
    assert(!game_util_can_play_hand());
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_PAIR;
    assert(game_util_can_play_hand());

    /* The Arm: level 2 Pair (25 chips/3 mult) drops to level 1 (10/2)
       before scoring and arms Matador; level 1 does not trigger. */
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_ARM;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] = 1;
    game_util_level_up_hand(GAME_POKER_HAND_PAIR, 1);
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] == 2);
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR] == 25);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_PAIR] == 3);
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_PAIR;
    g_game_state.scoring.current_base_chips = 25;
    g_game_state.scoring.current_base_mult = 3;
    game_util_apply_hand_start_boss_effects();
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] == 1);
    assert(g_game_state.scoring.current_base_chips == 10);
    assert(g_game_state.scoring.current_base_mult == 2);
    assert(g_game_state.boss.boss_triggered == true);
    game_util_apply_hand_start_boss_effects();
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] == 1);
    assert(g_game_state.boss.boss_triggered == false);

    /* The Ox uses the round's most_played_poker_hand (not live stats). */
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_OX;
    g_game_state.boss.boss_most_played_hand = GAME_POKER_HAND_HIGH_CARD;
    g_game_state.stats.most_played_poker_hand = GAME_POKER_HAND_PAIR;
    g_game_state.economy.wealth = 17;
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_PAIR;
    game_util_apply_hand_start_boss_effects();
    assert(g_game_state.economy.wealth == 17);
    assert(!g_game_state.boss.boss_triggered);
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_HIGH_CARD;
    game_util_apply_hand_start_boss_effects();
    assert(g_game_state.economy.wealth == 0);
    assert(g_game_state.boss.boss_triggered);
    printf("  PASS: Eye/Mouth record at play; Arm levels down before scoring; Ox uses round most-played\n");
}

static void test_boss_serpent_draw_three_ignoring_hand_size(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_SERPENT;
    g_game_state.run.base_hand_size = 8;
    g_game_state.current_deck.card_count = 20;
    g_game_state.hand.card_count = 6;        /* ordinary space = 2 */
    assert(game_util_get_draw_count() == 2); /* initial deal: normal space */
    g_game_state.run.hands_played_in_round = 1;
    assert(game_util_get_draw_count() == 3); /* after play: 3 ignoring hand size */
    g_game_state.run.hands_played_in_round = 0;
    g_game_state.run.discards_used_in_round = 1;
    assert(game_util_get_draw_count() == 3); /* after discard: 3 */
    g_game_state.current_deck.card_count = 2;
    assert(game_util_get_draw_count() == 2); /* capped by draw pile */
    g_game_state.current_deck.card_count = 20;
    g_game_state.boss_disabled = true;
    assert(game_util_get_draw_count() == 2); /* disabled Serpent: normal space */
    printf("  PASS: Serpent draws min(3, deck) after play/discard, not before, and not when disabled\n");
}

static void test_boss_wheel_oops_probability(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_WHEEL;
    struct Card card;
    memset(&card, 0, sizeof(card));
    g_game_state.jokers.joker_count = 3;
    for (int i = 0; i < 3; i++)
        g_game_state.jokers.jokers[i].type = JOKER_TYPE_OOPS_ALL_6S;
    int flipped = 0;
    for (int i = 0; i < 20; i++)
        if (game_util_stay_flipped(&card))
            flipped++;
    assert(flipped == 20); /* 1/7 doubled 3x -> 8/7, always true */
    /* A Crimson-debuffed Oops (index 0 disabled) drops back to 4/7. */
    g_game_state.boss.current_boss = BOSS_TYPE_CRIMSON_HEART;
    g_game_state.boss.boss_crimson_debuffed_joker = 0;
    g_game_state.run.blind = GAME_BLIND_BOSS;
    assert(game_util_get_joker_type_count(JOKER_TYPE_OOPS_ALL_6S) == 2);
    printf("  PASS: Wheel chance uses Oops! All 6s copies and excludes debuffed copies\n");
}

static void test_boss_most_played_update_tie_order(void) {
    reset_state();
    g_game_state.stats.poker_hands_played[GAME_POKER_HAND_HIGH_CARD] = 0;
    g_game_state.stats.poker_hands_played[GAME_POKER_HAND_PAIR] = 3;
    g_game_state.stats.poker_hands_played[GAME_POKER_HAND_FLUSH] = 2;
    game_util_update_most_played_poker_hand();
    assert(g_game_state.boss.boss_most_played_hand == GAME_POKER_HAND_PAIR);
    /* Same count: the higher-tier hand wins (Flush order 7 < Pair order 11). */
    g_game_state.stats.poker_hands_played[GAME_POKER_HAND_FLUSH] = 3;
    game_util_update_most_played_poker_hand();
    assert(g_game_state.boss.boss_most_played_hand == GAME_POKER_HAND_FLUSH);
    g_game_state.stats.poker_hands_played[GAME_POKER_HAND_STRAIGHT] = 4;
    game_util_update_most_played_poker_hand();
    assert(g_game_state.boss.boss_most_played_hand == GAME_POKER_HAND_STRAIGHT);
    printf("  PASS: most_played_poker_hand scans counts with higher-tier tie order\n");
}

static void test_boss_flint_modify_hand_rounding_and_trigger(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_FLINT;
    g_game_state.scoring.current_base_chips = 15;
    g_game_state.scoring.current_base_mult = 5;
    game_util_apply_hand_modify_boss_effects();
    assert(g_game_state.scoring.current_base_chips == 8); /* floor(15*0.5+0.5) */
    assert(g_game_state.scoring.current_base_mult == 3);  /* floor(5*0.5+0.5) */
    assert(g_game_state.boss.boss_triggered);
    g_game_state.scoring.current_base_chips = 0;
    g_game_state.scoring.current_base_mult = 1;
    game_util_apply_hand_modify_boss_effects();
    assert(g_game_state.scoring.current_base_chips == 0);
    assert(g_game_state.scoring.current_base_mult == 1);
    g_game_state.boss.boss_triggered = false;
    g_game_state.boss_disabled = true;
    g_game_state.scoring.current_base_chips = 15;
    g_game_state.scoring.current_base_mult = 5;
    game_util_apply_hand_modify_boss_effects();
    assert(g_game_state.scoring.current_base_chips == 15 && g_game_state.scoring.current_base_mult == 5);
    assert(!g_game_state.boss.boss_triggered);
    printf("  PASS: Flint modify_hand floor(x*0.5+0.5) with minimums and Matador trigger; disabled skips\n");
}

static void test_boss_fish_prepped_draw(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_FISH;
    memset(g_test_cards, 0, sizeof(g_test_cards));
    game_apply_boss_effect(BOSS_TYPE_THE_FISH);
    assert(!g_game_state.boss.boss_fish_prepped);
    assert(!game_util_stay_flipped(&g_test_cards[0]));
    game_util_press_play_boss_effects();
    assert(g_game_state.boss.boss_fish_prepped);
    assert(game_util_stay_flipped(&g_test_cards[0]));
    game_util_drawn_to_hand_boss_effects();
    assert(!g_game_state.boss.boss_fish_prepped);
    assert(!game_util_stay_flipped(&g_test_cards[0]));
    printf("  PASS: Fish arms on play, keeps drawn cards face down, clears after the draw\n");
}

static void test_boss_debuffed_scoring_card_triggers_matador_flag(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_CLUB;
    memset(g_test_cards, 0, sizeof(g_test_cards));
    g_game_state.played_hand.card_count = 1;
    g_game_state.played_hand.cards[0] = &g_test_cards[0];
    g_test_cards[0].selected = true;
    g_test_cards[0].debuffed = true;
    game_util_apply_hand_start_boss_effects();
    assert(g_game_state.boss.boss_triggered);
    /* A debuffed non-scoring card does not trigger the blind. */
    g_test_cards[0].selected = false;
    game_util_apply_hand_start_boss_effects();
    assert(!g_game_state.boss.boss_triggered);
    /* No debuffed scoring card -> no trigger. */
    g_test_cards[0].selected = true;
    g_test_cards[0].debuffed = false;
    game_util_apply_hand_start_boss_effects();
    assert(!g_game_state.boss.boss_triggered);
    printf("  PASS: Matador trigger is armed by a debuffed scoring card, not held cards\n");
}

/* =========================================================================
 * #1853: a consumed consumable must not be usable again
 *
 * game_use_consumable() indexed consumables.items[] with no range check. The
 * cleanup path shifts the tail down and decrements item_count but leaves a
 * byte-for-byte copy of the consumed item in the vacated slot, and clamps
 * highlighted_item to 0 rather than to item_count - 1. With one tarot held,
 * item_count goes 1 -> 0 and highlighted_item 0 -> -1 -> 0, so the handler read
 * items[0] while holding zero consumables and started the tarot again. Each
 * repeat deleted more cards: one tarot could empty the deck.
 *
 * This drives the real index arithmetic rather than poking a flag.
 * ========================================================================= */
static void test_consumed_consumable_is_not_reusable(void) {
    printf("--- Section 8: #1853 consumed consumable is spent ---\n");

    /* One tarot in slot 0, as after picking one up. */
    reset_state();
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_HANGED_MAN;
    g_game_state.ui_anim.highlighted_item = 0;

    /* First use is legitimate. */
    bool started = game_use_consumable();
    printf("  consumables.item_count=%d highlighted=%d -> use=%d\n", g_game_state.consumables.item_count,
           g_game_state.ui_anim.highlighted_item, (int)started);

    /* Now the cleanup that #1853 governs: shift down, decrement, clamp. */
    int hl = g_game_state.ui_anim.highlighted_item;
    for (int j = hl + 1; j < g_game_state.consumables.item_count; j++)
        g_game_state.consumables.items[j - 1] = g_game_state.consumables.items[j];
    g_game_state.consumables.item_count--;
    g_game_state.ui_anim.highlighted_item--;
    if (g_game_state.ui_anim.highlighted_item < 0)
        g_game_state.ui_anim.highlighted_item = 0;
    /* The fix also clears the vacated tail; mirror it so the test tracks the
     * fixed cleanup rather than the old one. */
    if (g_game_state.consumables.item_count >= 0 && g_game_state.consumables.item_count < MAX_CONSUMABLES)
        memset(&g_game_state.consumables.items[g_game_state.consumables.item_count], 0,
               sizeof(g_game_state.consumables.items[0]));

    assert(g_game_state.consumables.item_count == 0);

    /* The spent tarot must be refused, not resolved a second time. */
    bool reused = game_use_consumable();
    printf("  after cleanup: item_count=%d highlighted=%d -> reuse=%d\n", g_game_state.consumables.item_count,
           g_game_state.ui_anim.highlighted_item, (int)reused);
    assert(reused == false);
    printf("  PASS: a spent consumable cannot be used again\n");

    /* Out-of-range indices generally must be refused, not just this one. */
    g_game_state.ui_anim.highlighted_item = 3;
    assert(game_use_consumable() == false);
    g_game_state.ui_anim.highlighted_item = -1;
    assert(game_use_consumable() == false);
    printf("  PASS: out-of-range highlighted_item is refused\n");

    /* And a genuinely held consumable still works — the guard is not a blanket. */
    reset_state();
    g_game_state.consumables.item_count = 2;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_HANGED_MAN;
    g_game_state.consumables.items[1].type = ITEM_TYPE_PLANET;
    g_game_state.consumables.items[1].planet.type = 0;
    g_game_state.ui_anim.highlighted_item = 1;
    assert(game_use_consumable() == true);
    printf("  PASS: a held consumable is still usable\n");
}

/* =========================================================================
 * #1855: a tarot spent in a PACK cannot be used again
 * ========================================================================= */

/* Linking game_use_booster_item() pulls in the booster/joker helpers, which this
 * test does not exercise. Behaviour here is irrelevant to #1855 -- the guard is
 * about the range and the available flag, both of which return false before any
 * of these are reached for a spent item. */
bool game_util_is_joker_slot_available(void) {
    return true;
}
bool game_util_is_consumable_slot_available(void) {
    return true;
}
void game_init_booster_items(void) {
}
int anim_create_track(float *target, float end_val, float duration, AnimEaseType easing) {
    return -1;
}
AnimTrack *anim_get_track(int track_id) {
    return NULL;
}
void anim_start(int track_id) {
}
void anim_stop(int track_id) {
}
int anim_to(float *target, float end_val, float duration, AnimEaseType easing) {
    return -1;
}

/*
 * game_use_booster_item() is the pack-side twin of game_use_consumable(), and
 * unlike it (#1853) it had no guard at all.
 *
 * The reason is structural. TAROT_CLEANUP's INPUT_FOCUSED_ZONE_BOOSTER_ITEMS
 * branch does not shift the array the way INPUT_FOCUSED_ZONE_CONSUMABLES does:
 *
 *     consumables:  shift tail down, item_count--, clear vacated slot
 *     booster:      available = false, booster_item_count--
 *
 * Nothing compacts booster_items[], so a spent tarot keeps its slot, its
 * ITEM_TYPE_TAROT tag and its payload. The only thing that distinguishes it from
 * a live one is `available`, which game_use_booster_item() never looked at.
 */
static void test_1855_spent_pack_tarot_is_spent(void) {
    printf("--- Section 8b: #1855 spent pack tarot is spent ---\n");
    reset_state();

    /* A pack holding one tarot, selected, and still available. */
    g_game_state.shop.booster_item_count = 1;
    g_game_state.shop.booster_items[0].type = ITEM_TYPE_TAROT;
    g_game_state.shop.booster_items[0].info.tarot.type = TAROT_TYPE_HANGED_MAN;
    g_game_state.shop.booster_items[0].available = true;
    g_game_state.ui_anim.highlighted_item = 0;

    /* #2929: a pack tarot now follows the reference room-or-owned gate, so
     * give the pack user a free consumable slot and a valid prior card for
     * the Fool; the guard under test is the spent-pack slot, not that gate. */
    g_game_state.economy.consumable_slots = 2;
    g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_TAROT;
    g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_MAGICIAN;
    g_game_state.shop.booster_items[0].info.tarot.type = TAROT_TYPE_FOOL;
    bool first = game_use_booster_item();
    printf("  first use: started=%d (expect 1)\n", (int)first);
    assert(first == true);

    /* Now the exact cleanup TAROT_CLEANUP performs for the pack zone: mark the
     * slot dead and drop the count. Note it does NOT shift or clear. */
    g_game_state.shop.booster_items[0].available = false;
    g_game_state.shop.booster_item_count--;

    assert(g_game_state.shop.booster_item_count == 0);
    /* The stale copy is still there, with its tarot type intact. That is the
     * trap this test walks into. */
    assert(g_game_state.shop.booster_items[0].type == ITEM_TYPE_TAROT);

    bool reused = game_use_booster_item();
    printf("  after cleanup: count=%d available=%d -> reuse=%d\n", g_game_state.shop.booster_item_count,
           (int)g_game_state.shop.booster_items[0].available, (int)reused);
    assert(reused == false);
    printf("  PASS: a spent pack tarot cannot be used again\n");

    /* A second tarot in a live pack must still work -- the guard is not a
     * blanket refusal, and the boundary index must be accepted. */
    reset_state();
    g_game_state.shop.booster_item_count = 2;
    g_game_state.shop.booster_items[0].type = ITEM_TYPE_TAROT;
    g_game_state.shop.booster_items[0].info.tarot.type = TAROT_TYPE_HANGED_MAN;
    g_game_state.shop.booster_items[0].available = true;
    g_game_state.shop.booster_items[1].type = ITEM_TYPE_CARD;
    g_game_state.shop.booster_items[1].available = true;
    g_game_state.ui_anim.highlighted_item = 1;
    assert(game_use_booster_item() == true);
    printf("  PASS: a live pack item at the last index is still usable\n");

    /* Out-of-range indices are refused rather than read out of bounds. */
    g_game_state.ui_anim.highlighted_item = 2;
    assert(game_use_booster_item() == false);
    g_game_state.ui_anim.highlighted_item = -1;
    assert(game_use_booster_item() == false);
    printf("  PASS: out-of-range highlighted_item is refused\n");
}

/* =========================================================================
 * Main
 * ========================================================================= */

/* ═══ #2754: a boss ability exists only on the boss's own blind ═══════
 *
 * current_boss is picked at the START of the ante so the blind-select card can
 * name the boss, so any effect site that reads it directly applies the ability
 * to the Small and Big blinds too. Reported as "forced to play 5 cards despite
 * no active boss blind". */
static void test_boss_ability_is_blind_scoped(void) {
    reset_state();
    add_standard_deck_cards();

    // The ante's boss is The Psychic, but we are on the Small blind.
    g_game_state.boss.current_boss = BOSS_TYPE_THE_PSYCHIC;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.scoring.selected_cards_count = 1;
    assert(game_util_active_boss() == BOSS_TYPE_NONE);
    assert(game_util_can_play_hand() == true); /* the reported bug */

    // On the boss blind itself the rule is exactly as before.
    g_game_state.run.blind = GAME_BLIND_BOSS;
    assert(game_util_active_boss() == BOSS_TYPE_THE_PSYCHIC);
    assert(game_util_can_play_hand() == false);
    g_game_state.scoring.selected_cards_count = 5;
    assert(game_util_can_play_hand() == true);

    // The Needle / Water limits are the boss's too.
    g_game_state.boss.current_boss = BOSS_TYPE_THE_NEEDLE;
    g_game_state.run.blind = GAME_BLIND_LARGE;
    assert(game_util_active_boss() == BOSS_TYPE_NONE);

    // Crimson Heart's joker debuff must not apply outside its blind either.
    g_game_state.boss.current_boss = BOSS_TYPE_CRIMSON_HEART;
    g_game_state.jokers.joker_count = 2;
    g_game_state.boss.boss_crimson_debuffed_joker = 1;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    assert(game_util_is_joker_debuffed(&g_game_state.boss, 1) == false);
    g_game_state.run.blind = GAME_BLIND_BOSS;
    assert(game_util_is_joker_debuffed(&g_game_state.boss, 1) == true);

    printf("  PASS: boss abilities are scoped to the boss blind (#2754)\n");
}

int main(void) {
    printf("--- Section 1: game_apply_boss_effect ---\n");
    test_apply_boss_manacle();
    test_apply_boss_needle();
    test_apply_boss_water();
    test_apply_boss_amber_acorn();
    test_apply_boss_flint();
    test_apply_boss_verdant_leaf_debuffs_all();
    test_apply_boss_verdant_disabled_no_debuff();
    test_apply_boss_club_debuffs();
    test_apply_boss_goad_debuffs();
    test_apply_boss_head_debuffs();
    test_apply_boss_window_debuffs();
    test_apply_boss_plant_debuffs_face_cards();
    test_apply_boss_pillar_debuffs_played();
    test_apply_boss_wall_sets_boss();
    test_apply_boss_psychic_sets_boss();
    test_apply_boss_violet_vessel_sets_boss();
    test_apply_boss_tooth_sets_boss();
    test_apply_boss_ox_sets_boss();
    test_apply_boss_abyss_sets_boss();
    test_apply_boss_eye_sets_boss();
    test_apply_boss_mouth_sets_boss();
    test_apply_boss_hook_sets_boss();
    test_apply_boss_arm_sets_boss();
    test_apply_boss_black_hole_debuffs_all();
    test_apply_boss_gauntlet_sets_boss();

    printf("\n--- #2754: blind-scoped boss abilities ---\n");
    test_boss_ability_is_blind_scoped();

    printf("\n--- Section 2: game_util_is_card_debuffed_by_boss ---\n");
    test_debuff_suit_clubs();
    test_debuff_suit_spades();
    test_debuff_suit_hearts();
    test_debuff_suit_diamonds();
    test_debuff_suit_stone_immune();
    test_debuff_plant_face_cards();
    test_debuff_pillar_played_this_ante();
    test_debuff_verdant_leaf_all();
    test_debuff_verdant_leaf_disabled();
    test_debuff_black_hole_non_stone();
    test_debuff_null_card_returns_false();
    test_debuff_negative_boss_returns_false();

    printf("\n--- Section 3: game_util_get_boss_mult ---\n");
    test_boss_mult_values();
    test_boss_mult_invalid_boss();
    test_boss_mult_range();

    printf("\n--- Section 4: game_util_pick_boss_blind ---\n");
    test_pick_boss_ante1();
    test_pick_boss_ante8_showdown();
    test_pick_boss_ante7_not_showdown();
    test_pick_boss_challenge_bans();
    test_pick_boss_not_challenge_shows_banned();
    test_pick_boss_all_showdown_types_can_appear();
    test_pick_boss_returns_fallback();
    test_pick_boss_ante8_all_banned();
    test_pick_boss_custom_never_selected();
    test_boss_rewards_and_effective_mult();

    printf("\n--- Section 5: Chicot interaction ---\n");
    test_chicot_disables_card_debuff();
    test_chicot_disables_press_play_boss_effects();
    test_chicot_disables_drawn_to_hand_boss_effects();
    test_chicot_disables_reset_boss_round_state_early_exit();
    test_chicot_apply_boss_effect_still_sets_boss();

    printf("\n--- Section 5b: stay_flipped (#1596) ---\n");
    test_stay_flipped_rules();

    printf("\n--- Section 6: State reset ---\n");
    test_clear_boss_effects_manacle_reverses();
    test_clear_boss_effects_resets_all_state();
    test_clear_boss_effects_crimson_restores_joker();
    test_clear_boss_effects_eclipse_restores_jokers();
    test_clear_boss_effects_amber_acorn_restores_jokers();
    test_clear_boss_effects_resets_debuffed_flags();
    test_reset_boss_round_state_clears_eyes();
    test_reset_boss_round_state_crimson_restores_joker();
    test_reset_boss_round_state_eclipse_restores_jokers();
    test_reset_boss_round_state_prep_flags_cleared();

    printf("\n--- Section 7: #2933 boss parity ---\n");
    test_boss_needle_water_manacle_apply_and_disable();
    test_boss_disable_clears_debuffs_and_flags();
    test_boss_amber_acorn_single_joker_flips();
    test_boss_chicot_at_apply_disables_and_restores();
    test_boss_verdant_leaf_sell_disables();
    test_boss_crimson_heart_selection_and_prep();
    test_boss_cerulean_bell_forced_card();
    test_boss_hook_discards_two_unselected();
    test_boss_tooth_charges_played_cards_and_debt();
    test_boss_arm_ox_eye_mouth_score_start();
    test_boss_most_played_update_tie_order();
    test_boss_serpent_draw_three_ignoring_hand_size();
    test_boss_wheel_oops_probability();
    test_boss_flint_modify_hand_rounding_and_trigger();
    test_boss_fish_prepped_draw();
    test_boss_debuffed_scoring_card_triggers_matador_flag();

    test_consumed_consumable_is_not_reusable();
    test_1855_spent_pack_tarot_is_spent();

    printf("\n=== All boss effects tests passed ===\n");
    return 0;
}
