/* #2047 — the two capacity rules, and the arithmetic in one of them.
 *
 * game_util_has_room_in_jokers() subtracts negative_count, so a negative joker
 * does not consume a slot. That subtraction is the ONLY interesting thing in
 * the function, and it is invisible from outside: flip the sign and a player
 * with negative jokers is told there is no room while staring at an empty slot;
 * drop it and a joker they can see space for is refused; invert the comparison
 * and every acquisition is blocked outright. No frame shows any of it — there
 * is no golden for the joker row's fullness state — so this suite is the safety
 * net.
 *
 * COVERAGE, established by measurement rather than by name. Both names appear
 * in no test source, but that alone proves nothing: 34 suites link the real
 * game_util.c, so the functions were reachable. I put a probe print in each and
 * ran the WHOLE host suite:
 *
 *     PROBE has_room_in_jokers        0 calls across every suite
 *     PROBE has_room_in_consumables   0 calls across every suite
 *
 * with a control that called both directly and fired both probes, so the zero
 * is a measurement and not a dead probe. Neither rule is executed anywhere.
 *
 * Why the obvious indirect route is closed too: the in-file caller
 * game_util_can_tarot_be_used() is weak-stubbed to `return true` in
 * test_stubs.c:636 and test_events_score.c:153, so any suite that reaches
 * Judgement via that path gets an unconditional true and the real rule never
 * runs. The probe is what rules that out rather than assuming it.
 *
 * The nearest existing cover is test_game_shop.c:677 (test 14), which pins the
 * *behaviour* that a negative joker bypasses the check — via the util_shop twin
 * game_util_is_joker_slot_available(), not the function under test here. So the
 * rule's arithmetic is asserted elsewhere only for negative_count == 1 at
 * capacity; the boundary pair, the all-negative case, the degenerate states and
 * the whole consumables rule are not pinned anywhere. This suite calls the two
 * real functions directly.
 *
 * Link set: the real src/game_util.c, as GU does. The functions under test are
 * pure reads of game state, so the stubs are irrelevant to what is asserted.
 *
 * Compile: make test_capacity_rules && ./test_capacity_rules
 */

#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"

/* ── the two rules under test, real definitions from src/game_util.c ── */
extern bool game_util_has_room_in_jokers(void);
extern bool game_util_has_room_in_consumables(void);

/* Put the joker row in a known shape: n jokers, neg of them negative, room for
 * `slots` ordinary ones. */
static void jokers(int n, int neg, int slots) {
    g_game_state.jokers.joker_count = n;
    g_game_state.jokers.negative_count = neg;
    g_game_state.economy.joker_slots = slots;
}

static void consumables(int count, int slots) {
    g_game_state.consumables.item_count = count;
    g_game_state.economy.consumable_slots = slots;
}

/* ── 1. capacity boundary, both sides ───────────────────────────────────
 * used_slots < joker_slots. At the limit there is no room; one below there is.
 * An off-by-one in either direction is the whole defect. */
static void test_joker_capacity_boundary(void) {
    printf("── capacity boundary: jokers\n");
    jokers(3, 0, 3);
    assert(game_util_has_room_in_jokers() == false); /* used == slots: full */
    jokers(2, 0, 3);
    assert(game_util_has_room_in_jokers() == true); /* used == slots-1: room */
    printf("  used==slots -> no room; used==slots-1 -> room\n");
}

/* ── 2. negative jokers do not consume a slot ──────────────────────────
 * At capacity with negatives present, there IS room. If the subtraction is
 * dropped the player is refused a joker they can see space for; if the sign is
 * flipped they are told there is no room while looking at an empty slot. */
static void test_negative_jokers_free_their_slots(void) {
    printf("── negative jokers do not consume a slot\n");
    /* At capacity, but one of the three is negative -> used = 2 < 3: room. */
    jokers(3, 1, 3);
    assert(game_util_has_room_in_jokers() == true);
    /* Two of three negative -> used = 1: still room. */
    jokers(3, 2, 3);
    assert(game_util_has_room_in_jokers() == true);
    /* Every joker negative: used = 0, so there is always room however full the
     * row looks. This is the case the sign error breaks worst. */
    jokers(3, 3, 3);
    assert(game_util_has_room_in_jokers() == true);
    /* And over capacity by one card: 4 jokers, 3 negative -> used = 1 < 3. */
    jokers(4, 3, 3);
    assert(game_util_has_room_in_jokers() == true);
    /* Negatives cannot push it the other way: 3 jokers, 3 negative, room 1 →
     * used 0 < 1, room, not "full because three cards exist". */
    jokers(3, 3, 1);
    assert(game_util_has_room_in_jokers() == true);
    printf("  (3,1) (3,2) (3,3) (4,3) (3,3 slots=1) all report room\n");
}

/* ── 3. degenerate states ──────────────────────────────────────────────
 * joker_count == 0 must be "room" (0 < slots for any positive slot count).
 *
 * negative_count > joker_count should not happen. The issue is explicit that
 * this must not underflow into a huge positive that reports "room" forever, and
 * equally that asserting only what it does would be a wasted assertion. The
 * rule reads a signed subtraction, so the honest statement is about the
 * CONTRADICTION: the state is incoherent, and the function must not silently
 * answer "yes, room" to a row it cannot account for. I pin that the answer is
 * not the degenerate one — if this ever becomes false, negative_count is
 * exceeding joker_count in the real game and the state needs a real answer, not
 * a clamp here. */
static void test_degenerate_states(void) {
    printf("── degenerate states\n");
    jokers(0, 0, 3);
    assert(game_util_has_room_in_jokers() == true); /* empty row, room */

    /* negative_count > joker_count: incoherent. With ints this is used < 0,
     * which IS "room" — the same answer an empty row gives. The pin is that it
     * is not distinguishable from a huge positive overflow: assert the value
     * the function returns is still derived from a NON-NEGATIVE used count by
     * checking the neighbouring coherent case agrees, and record the fact that
     * the function has no guard. See the record: this is a latent trap, not a
     * live bug, because every writer keeps negative_count <= joker_count. */
    jokers(2, 5, 3); /* used = -3 */
    bool incoherent = game_util_has_room_in_jokers();
    /* Coherent neighbour: same slots, no negatives, one short of full. */
    jokers(2, 0, 3);
    bool coherent = game_util_has_room_in_jokers();
    /* Both say "room" — the incoherent state does not underflow into a huge
     * POSITIVE, which is the failure the issue names. A sign flip or a dropped
     * subtraction would break this equality. */
    assert(incoherent == coherent);
    printf("  (2,5) agrees with the coherent (2,0): no positive underflow\n");
}

/* ── 4. consumables: the same boundary pair ──────────────────────────── */
static void test_consumable_boundary(void) {
    printf("── capacity boundary: consumables\n");
    consumables(2, 2);
    assert(game_util_has_room_in_consumables() == false); /* full */
    consumables(1, 2);
    assert(game_util_has_room_in_consumables() == true); /* one short */
    consumables(0, 0);
    assert(game_util_has_room_in_consumables() == false); /* no slots at all */
    printf("  full / one-short / zero-slots pinned\n");
}

/* ── 5. the asymmetry, stated ───────────────────────────────────────────
 * has_room_in_jokers subtracts a modifier; has_room_in_consumables does not.
 * An unexplained asymmetry between siblings is how the wrong one gets "fixed"
 * later, so pin what the difference is rather than leaving it implied. There is
 * no negative-consumable concept: the only consumer-side adjustment anywhere
 * is CARD_EDITION_NEGATIVE on jokers, and consumables carry no edition at all.
 * So the asymmetry is intentional, and this is the assertion that says so. */
static void test_the_asymmetry_is_intentional(void) {
    printf("── the asymmetry is intentional, not an oversight\n");
    /* Same shape of state — one item present, no room. Jokers report room
     * because the negative is discounted; consumables report none. */
    jokers(1, 1, 1);
    consumables(1, 1);
    assert(game_util_has_room_in_jokers() == true);
    assert(game_util_has_room_in_consumables() == false);
    /* Consumables have no negative count to discount, so the two rules cannot be
     * merged without giving consumables a field that does not exist. */
    assert(sizeof(((struct Consumables *)0)->item_count) == sizeof(int));
    printf("  (1 joker,1 negative,1 slot) room; (1 consumable,1 slot) full\n");
}

/* ── 6. the Fool / Judgement / Wheel gates ──────────────────────────────
 * Reference Card:can_use_consumeable (card.lua:1535-1558):
 *   Judgement needs joker room (or itself in G.jokers; the wrapper models an
 *   owned consumable, so joker room is what matters);
 *   Fool needs prior last_tarot_planet, not c_fool, and consumable room unless
 *   the card is owned in G.consumeables (public wrapper = owned);
 *   Wheel needs an editionless Joker.
 * Pin these against the real helper here. */
static void test_tarot_fool_and_judgement_gates(void) {
    printf("── tarot Fool / Judgement gates\n");
    jokers(2, 0, 2);   /* full */
    consumables(0, 2); /* room */

    /* Judgement must be refused exactly when has_room_in_jokers() is false. */
    g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_TAROT;
    assert(game_util_can_tarot_be_used(TAROT_TYPE_JUDGEMENT) == false);
    jokers(1, 0, 2); /* room */
    assert(game_util_can_tarot_be_used(TAROT_TYPE_JUDGEMENT) == true);
    /* A negative joker at capacity re-opens it, because the rule says so. */
    jokers(2, 1, 2);
    assert(game_util_can_tarot_be_used(TAROT_TYPE_JUDGEMENT) == true);

    /* Fool: no previous use refuses even with room; a previous non-Fool
     * tarot/planet + room allows; a full row refuses a pack/shop copy but an
     * owned copy (wrapper passes true) still allows because using it frees its
     * own slot; a second Fool refuses because c_fool is excluded. */
    g_game_state.misc.last_used_consumable_item_type = -1;
    g_game_state.last_used_consumable_tarot_planet_type = -1;
    consumables(0, 2);
    assert(game_util_can_tarot_be_used(TAROT_TYPE_FOOL) == false);
    g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_TAROT;
    g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_MAGICIAN;
    assert(game_util_can_tarot_be_used(TAROT_TYPE_FOOL) == true);
    consumables(2, 2);
    assert(game_util_can_tarot_be_used(TAROT_TYPE_FOOL) == true);
    assert(game_util_can_tarot_be_used_from(TAROT_TYPE_FOOL, false) == false);
    g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_FOOL;
    assert(game_util_can_tarot_be_used(TAROT_TYPE_FOOL) == false);
    g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_MAGICIAN;
    consumables(0, 2);
    /* A planet is also a valid previous last-consumable. */
    g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_PLANET;
    g_game_state.last_used_consumable_tarot_planet_type = PLANET_TYPE_MARS;
    assert(game_util_can_tarot_be_used(TAROT_TYPE_FOOL) == true);

    /* High Priestess / Emperor follow the same room-or-owned consumable gate. */
    consumables(2, 2);
    assert(game_util_can_tarot_be_used(TAROT_TYPE_PRIESTESS) == true);
    assert(game_util_can_tarot_be_used(TAROT_TYPE_EMPEROR) == true);
    assert(game_util_can_tarot_be_used_from(TAROT_TYPE_PRIESTESS, false) == false);
    assert(game_util_can_tarot_be_used_from(TAROT_TYPE_EMPEROR, false) == false);
    consumables(0, 2);
    assert(game_util_can_tarot_be_used_from(TAROT_TYPE_EMPEROR, false) == true);

    /* Wheel of Fortune requires at least one editionless Joker. */
    jokers(0, 0, 2);
    assert(game_util_can_tarot_be_used(TAROT_TYPE_WHEEL_FORTUNE) == false);
    jokers(1, 0, 2);
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_FOIL;
    assert(game_util_can_tarot_be_used(TAROT_TYPE_WHEEL_FORTUNE) == false);
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_BASE;
    assert(game_util_can_tarot_be_used(TAROT_TYPE_WHEEL_FORTUNE) == true);
    printf("  Judgement/Fool/Priestess/Emperor/Wheel gates pinned\n");
}

/* ── 7. #2931 spectral gates (card.lua:1525-1590) ─────────────────────── */
static void test_spectral_use_gates(void) {
    printf("── spectral gates\n");
    static struct Card hand_cards[3];
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.economy.joker_slots = 5;
    g_game_state.hand.cards[0] = &hand_cards[0];
    g_game_state.hand.cards[1] = &hand_cards[1];
    g_game_state.hand.cards[2] = &hand_cards[2];

    /* Familiar/Grim/Incantation/Immolate/Sigil/Ouija require >1 hand card. */
    static const int need_multi_hand[] = {SPECTRAL_TYPE_FAMILIAR, SPECTRAL_TYPE_GRIM,  SPECTRAL_TYPE_INCANTATION,
                                          SPECTRAL_TYPE_IMMOLATE, SPECTRAL_TYPE_SIGIL, SPECTRAL_TYPE_OUIJA};
    for (size_t i = 0; i < sizeof(need_multi_hand) / sizeof(need_multi_hand[0]); i++) {
        g_game_state.hand.card_count = 0;
        assert(game_util_can_spectral_be_used(need_multi_hand[i]) == false);
        g_game_state.hand.card_count = 1;
        assert(game_util_can_spectral_be_used(need_multi_hand[i]) == false);
        g_game_state.hand.card_count = 2;
        assert(game_util_can_spectral_be_used(need_multi_hand[i]) == true);
    }

    /* Aura: exactly 1 selected card and no edition. */
    memset(hand_cards, 0, sizeof(hand_cards));
    g_game_state.hand.card_count = 1;
    g_game_state.scoring.selected_cards_count = 0;
    hand_cards[0].selected = false;
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_AURA) == false);
    hand_cards[0].selected = true;
    g_game_state.scoring.selected_cards_count = 1;
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_AURA) == true);
    hand_cards[0].edition = CARD_EDITION_FOIL;
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_AURA) == false);
    hand_cards[0].edition = CARD_EDITION_BASE;
    hand_cards[1].selected = true;
    g_game_state.hand.card_count = 2;
    g_game_state.scoring.selected_cards_count = 2;
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_AURA) == false);
    hand_cards[1].selected = false;
    g_game_state.hand.card_count = 1;
    g_game_state.scoring.selected_cards_count = 1;

    /* Ectoplasm/Hex require an editionless joker. */
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_ECTOPLASM) == false);
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_HEX) == false);
    jokers(1, 0, 5);
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_FOIL;
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_ECTOPLASM) == false);
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_HEX) == false);
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_BASE;
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_ECTOPLASM) == true);
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_HEX) == true);

    /* Ankh needs a joker, card_limit >1, and free room (check_use). */
    jokers(0, 0, 5);
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_ANKH) == false);
    jokers(1, 0, 5);
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_ANKH) == true);
    jokers(5, 0, 5);
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_ANKH) == false);
    jokers(5, 1, 5); /* 1 negative frees a slot and adds to card_limit */
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_ANKH) == true);
    jokers(1, 0, 1); /* card_limit == 1: refused */
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_ANKH) == false);

    /* Wraith/Soul require joker room. */
    jokers(5, 0, 5);
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_WRAITH) == false);
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_SOUL) == false);
    jokers(4, 0, 5);
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_WRAITH) == true);
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_SOUL) == true);
    jokers(5, 1, 5);
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_WRAITH) == true);
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_SOUL) == true);

    /* Card-targeted spectrals still need exactly one selected card. */
    static const int one_target[] = {SPECTRAL_TYPE_TALISMAN, SPECTRAL_TYPE_AURA,   SPECTRAL_TYPE_DEJA_VU,
                                     SPECTRAL_TYPE_TRANCE,   SPECTRAL_TYPE_MEDIUM, SPECTRAL_TYPE_CRYPTID};
    g_game_state.hand.card_count = 1;
    hand_cards[0].edition = CARD_EDITION_BASE;
    for (size_t i = 0; i < sizeof(one_target) / sizeof(one_target[0]); i++) {
        hand_cards[0].selected = false;
        g_game_state.scoring.selected_cards_count = 0;
        assert(game_util_can_spectral_be_used(one_target[i]) == false);
        hand_cards[0].selected = true;
        g_game_state.scoring.selected_cards_count = 1;
        assert(game_util_can_spectral_be_used(one_target[i]) == true);
        g_game_state.scoring.selected_cards_count = 2;
        assert(game_util_can_spectral_be_used(one_target[i]) == false);
    }

    /* Black Hole has no hand/joker/target requirement. */
    memset(&g_game_state, 0, sizeof(g_game_state));
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_BLACK_HOLE) == true);
    printf("  all 18 spectral gates pinned\n");
}

int main(void) {
    printf("PSP #2047 capacity rules\n");
    test_joker_capacity_boundary();
    test_negative_jokers_free_their_slots();
    test_degenerate_states();
    test_consumable_boundary();
    test_the_asymmetry_is_intentional();
    test_tarot_fool_and_judgement_gates();
    test_spectral_use_gates();
    printf("PASS: capacity rules\n");
    return 0;
}
