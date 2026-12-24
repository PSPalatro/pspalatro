#include "global.h"
#include <time.h>
#include <math.h>
#include <float.h> // DBL_MAX (#1071 endless overflow cap)
#include "debug_log.h"
#include "ui/panel_rects.h" // #2550: the deck card is region 61's
#include "ui/panel.h"       // #2554: the drop owns where the remaining hand rests
#ifdef PSP_LATRO_QA_INPUT
#include "qa_input.h" // [QA_HAND] markers (#1509)
#endif

struct Profile *game_get_current_profile(void) {
    int s = g_settings.profile;
    if (s < 0 || s >= PROFILE_COUNT)
        return NULL;
    return &g_profiles[s];
}

// #821: endless mode blind score (ante > 8). Port of Lua get_blind_amount,
// misc_functions.lua:946-975:
//   amounts = {300, 800, 2000, 5000, 11000, 20000, 35000, 50000}
//   if ante <= 8 then return amounts[ante]
//   a, b, c, d = amounts[8], 1.6, ante-8, 1 + 0.2*(ante-8)
//   amount = floor(a * (b + (k*c)^d)^c)          -- k = 0.75
//   amount = amount - amount % (10^floor(log10(amount)-1))  -- round down
//                                                             -- to 2 sig figs
// scaling selects the amounts row (ante_score_scaling: 0=default, 1, 2).
double game_get_ante_score_for_scaling(int scaling, int ante) {
    double ante_score[3][9] = {{100, 300, 800, 2000, 5000, 11000, 20000, 35000, 50000},
                               {100, 300, 900, 2600, 8000, 20000, 36000, 60000, 100000},
                               {100, 300, 1000, 3200, 9000, 25000, 60000, 110000, 200000}};

    if (scaling < 0 || scaling > 2)
        scaling = 0;
    if (ante <= 8)
        return ante_score[scaling][ante];

    double a = ante_score[scaling][8]; // amounts[8]
    double n = (double)(ante - 8);
    double k = 0.75;
    double amount = floor(a * pow(1.6 + pow(k * n, 1 + 0.2 * n), n));
    // #1071: absurd antes overflow the exponential to +inf → fmod(inf, …) = NaN
    // → blind score never satisfiable → soft-lock. Cap at a huge but finite
    // amount so the blind stays beatable.
    if (!isfinite(amount))
        amount = DBL_MAX / 16.0;
    amount = amount - fmod(amount, pow(10, floor(log10(amount)) - 1));
    return amount;
}

double game_get_ante_base_score() {
    double base = game_get_ante_score_for_scaling(g_game_state.run.ante_score_scaling, g_game_state.run.ante);
    // Plasma Deck: starting_params.ante_scaling=2 — blind chips are
    // get_blind_amount(ante) * mult * ante_scaling (blind.lua:107). The ×2
    // multiplies every blind (small/big/boss), on top of the stake scaling
    // profile. (PSP-4: was folded into ante_score_scaling row selection —
    // row 1 is not ×2 of row 0, so Plasma blinds were undersized.)
    if (g_game_state.modifiers.plasma_active)
        base *= 2.0;
    return base;
}

// Anaglyph Deck: "Gain a Double Tag after each Boss Blind" — back.lua
// trigger_effect adds tag_double at round eval when last_blind.boss
// (state_events.lua:1163). Called at the end of every cleared round; the
// boss gate mirrors last_blind.boss (run.blind is still the boss index
// during the cashout/WON_END flow). Defined here (not game_state.c) so the
// events cluster and every host test harness can link it.
void game_apply_anaglyph_boss_tag(void) {
    if (g_game_state.setup.selected_back == BACK_DECK_ANAGLYPH && g_game_state.run.blind == GAME_BLIND_BOSS) {
        tag_add_tag(TAG_TYPE_DOUBLE);
    }
}

// #821: Endless mode — continue the run past ante 8. The WON_END panel
// deleted the run save when it appeared; re-persist and enter the shop with
// run state (money, jokers, deck) intact. Reference: the win screen's
// 'Endless Mode' button just closes the overlay and the run resumes through
// the normal shop/blind flow (UI_definitions.lua:2775, state_events.lua:80).
void game_continue_endless(void) {
    g_game_state.cashout.cash_out_done = true;
    // #2793: the shop-switch checkpoint persists the endless run; writing
    // save.dat here would record the terminal WON_END stage instead.
    game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
}

double game_get_current_blind_score() {
    double score = game_get_ante_base_score();
    double mult = 1.0 + (double)g_game_state.run.blind * 0.5;

    // #2933: Blind:disable() (Chicot, Luchador, Verdant Leaf sale) halves
    // The Wall's chips (4x -> 2x), divides Violet Vessel's by 3 (6x -> 2x),
    // and leaves The Needle at 1x (blind.lua:356-415).
    if (g_game_state.run.blind == GAME_BLIND_BOSS && g_game_state.boss.current_boss >= 0)
        mult = game_util_get_effective_boss_mult(g_game_state.boss.current_boss);

    return score * mult;
}

void game_set_card_name(struct Card *card, char *name, size_t name_size) {
    char rank[10];

    if (card_is_stone(card)) {
        snprintf(name, name_size, "%s", "Stone Card");
        return;
    }

    switch (card->rank) {
    case CARD_RANK_JACK:
        snprintf(rank, sizeof(rank), "%s", "Jack");
        break;
    case CARD_RANK_QUEEN:
        snprintf(rank, sizeof(rank), "%s", "Queen");
        break;
    case CARD_RANK_KING:
        snprintf(rank, sizeof(rank), "%s", "King");
        break;
    case CARD_RANK_ACE:
        snprintf(rank, sizeof(rank), "%s", "Ace");
        break;
    default:
        snprintf(rank, sizeof(rank), "%d", card->rank + 2);
    }

    char suit[10];

    switch (card->suit) {
    case CARD_SUIT_HEARTS:
        snprintf(suit, sizeof(suit), "%s", "Hearts");
        break;
    case CARD_SUIT_DIAMONDS:
        snprintf(suit, sizeof(suit), "%s", "Diamonds");
        break;
    case CARD_SUIT_CLUBS:
        snprintf(suit, sizeof(suit), "%s", "Clubs");
        break;
    case CARD_SUIT_SPADES:
        snprintf(suit, sizeof(suit), "%s", "Spades");
        break;
    }

    snprintf(name, name_size, "%s of %s", rank, suit);
}

void game_discard_card(int i) {
    if (i < 0 || i >= g_game_state.hand.card_count)
        return;

    for (int j = i + 1; j < g_game_state.hand.card_count; j++) {
        g_game_state.hand.cards[j - 1] = g_game_state.hand.cards[j];
    }

    g_game_state.hand.card_count--;
}

void game_set_card_hand_initial_positions() {
    // set cards positions in hand
    for (int i = 0; i < g_game_state.hand.card_count; i++) {
        g_game_state.hand.cards[i]->draw.initial_x = g_game_state.hand.cards[i]->draw.x;
        g_game_state.hand.cards[i]->draw.initial_y = g_game_state.hand.cards[i]->draw.y;
    }
}

// #2473: the hand baseline is a real input to the layout (the scoring and
// booster flows move the hand up), not a dead indirection: hand_layout_hand_area()
// consumes it below. The draw reads the layout's result, so setting this means
// something without the renderer also having to honour it.
static float g_hand_y = DRAW_HAND_Y;

void game_set_hand_y(float y) {
    g_hand_y = y;
}

float game_get_hand_y() {
    // #2744: a hand has two bands inside the play area — 171 while
    // choosing, 217 while it scores — and the panel owns the y while it is in
    // either or travelling between them. A negative answer means "the choosing band's base
    // y", which is the caller's (the booster pack sets its own).
    float band = panel_hand_y();
    return band >= 0.0f ? band : g_hand_y;
}

// #2473: the hand's base transform belongs to src/hand_layout.c. This applies
// the layout to the arrange targets; the draw reads those targets (through the
// movement spring) and never computes them. The base angle is written here,
// on layout changes only — the per-frame update (game_update_ingame_hand)
// deliberately leaves angle and scale alone so a motion aimed at a hand card
// survives to the frame.
void game_set_card_hand_final_positions() {
    int count = g_game_state.hand.card_count;
    // #2562: in game the fan's area is 53's rect; elsewhere (the booster pack) it
    // is the shipped span. The stage is the fact that decides it, named once in
    // hand_layout so this path and the screen's per-frame update cannot disagree.
    struct HandFanArea area = hand_layout_hand_area_for_stage(g_game_state.stage_state.stage, game_get_hand_y());
    for (int i = 0; i < count; i++) {
        struct HandFanSlot slot = hand_layout_fan_slot(i, count, area);
        g_game_state.hand.cards[i]->draw.final_x = slot.x;
        g_game_state.hand.cards[i]->draw.final_y = slot.y;
        g_game_state.hand.cards[i]->draw.angle = slot.angle;
        // #2499: laying the card out IS the layout taking the target back from
        // a motion that aimed it (a discard's off-screen throw).
        g_game_state.hand.cards[i]->draw.motion_owns_target = false;
    }
}

void game_draw_card_into_hand() {
    if (g_game_state.current_deck.card_count == 0)
        return;
    g_game_state.hand.cards[g_game_state.hand.card_count] =
        g_game_state.current_deck.cards[g_game_state.current_deck.card_count - 1];
    g_game_state.hand.cards[g_game_state.hand.card_count]->selected = false;
    // PSP-170: spawn at the deck pile position so cards fly from the deck
    // to their hand slots instead of teleporting to screen center.
    g_game_state.hand.cards[g_game_state.hand.card_count]->draw.x =
        g_game_state.hand.cards[g_game_state.hand.card_count]->draw.initial_x = PANEL_DECK_CARD_X;
    g_game_state.hand.cards[g_game_state.hand.card_count]->draw.y =
        g_game_state.hand.cards[g_game_state.hand.card_count]->draw.initial_y = PANEL_DECK_CARD_Y;
    // #1010: final = spawn point too, so the movement spring parks the card
    // here until the next arrange event re-targets it to its hand slot (a
    // stale final would drag the card across the screen).
    g_game_state.hand.cards[g_game_state.hand.card_count]->draw.final_x = PANEL_DECK_CARD_X;
    g_game_state.hand.cards[g_game_state.hand.card_count]->draw.final_y = PANEL_DECK_CARD_Y;
    g_game_state.hand.card_count++;
    g_game_state.current_deck.card_count--;

    // QA observability (#2232): log the card that was actually dealt, by rank and
    // suit. The pre-existing "draw" event at events_actions.c:406 passes -1,-1,-1 —
    // one line per draw event, no card in it — so a seeded deal produced hand sizes
    // and nothing else, and a driver that must choose which cards to play had no
    // way to know what it was choosing from.
    {
        struct Card *dealt = g_game_state.hand.cards[g_game_state.hand.card_count - 1];
        debug_log_card("dealt", g_game_state.hand.card_count - 1, dealt->rank, dealt->suit, NULL, 0, false,
                       g_game_state.hand.card_count);
    }

    // #1596: flip-on-reveal. The card leaves the deck as a back — the reference's
    // deck area forces every card face-down (cardarea.lua:412-415) — and
    // CardArea:emplace turns it up as it lands (cardarea.lua:38-40), a pinch
    // with the face swapping at the minimum (§5.4). Asked here, at the draw, and
    // per card: that is where the reference asks, and it is what staggers the
    // reveal with the deal's own stagger (each card flips when it is dealt).
    // The Boss Blind's stay_flipped rule is what keeps a card down instead
    // (blind.lua:605-622) — that card is drawn face-down and never revealed.
    {
        // By pointer, not index: game_sort_hand() may reorder the hand after this.
        struct Card *drawn = g_game_state.hand.cards[g_game_state.hand.card_count - 1];
        drawn->facing = true;
        if (!game_util_stay_flipped(drawn))
            event_add_flip_card(drawn);
    }

    // game_set_card_hand_positions();
}

void game_ingame_discard_played_hand() {
    g_game_state.played_hand.card_count = 0;
}

void game_discard_selected_cards() {
    // #2933: reference discard_cards_from_highlighted clears forced_selection
    // on every playing card at discard start (state_events.lua:384-386).
    if (g_game_state.scoring.selected_cards_count > 0 && g_game_state.scoring.current_discards > 0) {
        for (int i = 0; i < g_game_state.full_deck.card_count; i++)
            g_game_state.full_deck.cards[i]->forced_selection = false;
        g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_NONE;
        g_game_state.scoring.current_base_chips = 0;
        g_game_state.scoring.current_base_mult = 0;
        g_game_state.scoring.current_xmult = 1.0;

        g_game_state.stats.cards_discarded += g_game_state.scoring.selected_cards_count;
        {
            struct Profile *p = game_get_current_profile();
            if (p)
                p->hands_discarded++;
        }

        // Challenge: discard cost
        if (g_game_state.modifiers.challenge_discard_cost > 0) {
            g_game_state.economy.wealth -= g_game_state.modifiers.challenge_discard_cost;
            if (g_game_state.economy.wealth < 0)
                g_game_state.economy.wealth = 0;
            debug_log_economy(g_game_state.economy.wealth, -g_game_state.modifiers.challenge_discard_cost,
                              "challenge_discard");
        }

        automated_event_set(AUTOMATED_EVENT_DISCARD, 0);
        g_game_state.scoring.current_discards--;
        g_game_state.run.discards_used_in_round++;

        debug_log_card("discard", -1, -1, -1, "none", 0, false, g_game_state.hand.card_count);
    }
}

// #2562: the played row's frame inside the table — one derivation, read by both
// row functions below (the played row and the scored row are the same band; only
// the scoring step distinguishes them). The region owns all four numbers, so
// neither function spells the arithmetic and the two cannot drift apart.
struct PlayedRowFrame {
    float center_x; // the row centres on the region's centre
    float span;     // the width the pitch may stretch into
    float rest_y;   // where a card that is not scoring sits
    float lift_y;   // where a scoring card steps to
};

static struct PlayedRowFrame played_row_frame(void) {
    struct PlayedRowFrame f;
    f.center_x = PANEL_TABLE_X + PANEL_TABLE_W / 2.0f;
    f.span = PANEL_TABLE_W - 16.0f;
    // #2744: one y for both — the scored row no longer steps up (ingame.md §8).
    f.rest_y = (float)PANEL_SCORED_Y;
    f.lift_y = (float)PANEL_SCORED_Y;
    return f;
}

void game_set_card_played_hand_final_position() {
    // #1013: anchor the played-hand spread to the play-area center (canvas),
    // not the hand-area left edge — cards used to land ~17px left of center.
    // #178: Use CANVAS_W instead of DRAW_HAND_WIDTH so played cards spread
    // across the full play area instead of being squeezed into the hand width.
    // #2562: "the play area" is region 53 now — the played row is the table's
    // content, so it reads the region's rect and band rather than CANVAS_X /
    // CANVAS_W and the pre-panel played-row y (95).
    struct PlayedRowFrame frame = played_row_frame();
    float center_x = frame.center_x;
    int count = g_game_state.played_hand.card_count;

    // #1769: the spread divided the whole canvas between the cards — 5 cards
    // got the canvas width / 6 of pitch each, but a card is only 34px wide, so the
    // row was positioned at even intervals that had nothing to do with card
    // size. That is the remaining "squeeze": the cards landed evenly, just
    // with arbitrary gaps. Pitch by the card's real width plus a gap, the
    // same way the scored row does, and centre the result. A hand that
    // exceeds the play area tightens the gap rather than overlapping.
    const float gap = 10.0f;
    // #1769: "spread across the play zone" — the played hand fills the play
    // area rather than sitting as a fixed-pitch cluster in the middle of it.
    // The pitch still tracks card width, so the relative spacing scales with
    // the cards. The row is stretched toward the available width, but only
    // part-way: a hand that filled the whole play area at full stretch would
    // strand a 2-card hand at the far edges, and a 5-card hand would jump
    // from a tight cluster to nearly edge-to-edge as soon as the count
    // crossed the stretch threshold. Blending the stretch by how much room
    // is actually left keeps both the spacing change and the row width
    // continuous as the card count grows. max_pitch caps the widest gap so
    // small hands never fly apart, and a hand too big for the play area
    // closes the gap down to a fit rather than overlapping.
    const float max_pitch = 78.0f;
    const float span = frame.span;
    float pitch = CARD_WIDTH + gap;
    if (count > 1) {
        float natural = pitch; // card width + gap
        float stretched = (span - CARD_WIDTH) / (float)(count - 1);
        if (stretched > max_pitch)
            stretched = max_pitch;
        // Blend: the more room the row has to give, the more of the stretch
        // it takes. At the point where a full stretch exactly fits, this
        // reduces to a full stretch; below that it degrades smoothly.
        float room = (stretched - natural) / (span - CARD_WIDTH - natural);
        if (room < 0.0f)
            room = 0.0f;
        if (room > 1.0f)
            room = 1.0f;
        pitch = natural + (stretched - natural) * room;
        // A hand too big for the play area closes the gap down to a fit.
        if ((count - 1) * pitch + CARD_WIDTH > span)
            pitch = (span - CARD_WIDTH) / (float)(count - 1);
    }
    float row_w = (count - 1) * pitch + CARD_WIDTH;
    // #1827: a card's final_x is its LEFT edge, so the row's bounding box is
    // [start_x, start_x + row_w) and centring that box puts the visual centre
    // half a card (17px) left of center_x. The played row measured 284 against a
    // 301 play-area centre. Offset by half a card so the row is centred on what
    // the eye sees; with one card this reduces to start_x == center_x, which is
    // what test_played_hand_placement.c:165 already asserted.
    float start_x = center_x - row_w / 2.0f + CARD_WIDTH / 2.0f;

    for (int i = 0; i < count; i++) {
        g_game_state.played_hand.cards[i]->draw.initial_x = g_game_state.played_hand.cards[i]->draw.x;
        g_game_state.played_hand.cards[i]->draw.initial_y = g_game_state.played_hand.cards[i]->draw.y;
        g_game_state.played_hand.cards[i]->draw.final_x = start_x + i * pitch;
        g_game_state.played_hand.cards[i]->draw.final_y =
            (g_game_state.played_hand.cards[i]->selected ? frame.lift_y : frame.rest_y);
    }
}

// Scored cards row: fan played cards above the scoreline with 6-degree rotation
void game_set_card_scored_row_positions() {
    int count = g_game_state.played_hand.card_count;
    if (count == 0)
        return;

    // #1013: center the scored row on the play area (canvas), not the whole
    // screen — SCREEN_WIDTH/2 ignored the 122px sidebar, so the fanned row
    // sat ~70px left of center. Also span (count-1)*overlap so the row is
    // exactly centered (the old count*overlap left a half-gap offset).
    // #2562: the play area is region 53 and the scored row is its upper band. The
    // pre-panel row_y was SCREEN_HEIGHT * 0.25f (68), which is 14 px ABOVE the
    // region's top edge (82): inside the table the scoring step is the band's
    // remaining 6 px, and the ceiling is the region's own.
    struct PlayedRowFrame frame = played_row_frame();
    float center_x = frame.center_x;
    float row_y = frame.lift_y;

    // #1769: the cards were pitched at 50% of their own width, so a 34px card
    // advanced only 17px and every card hid more than half of the one behind
    // it — the row read as a tight stack. Spread them with a real gap
    // instead, capped to the play area so a large hand still fits: the pitch
    // is the card width plus the gap, clamped so the whole row stays inside
    // CANVAS_W. A 5-card hand now takes 5*34 + 4*8 = 202px, which leaves the
    // cards visibly separate without shrinking them.
    const float gap = 8.0f;
    // #1769: stretch toward the play area using the same blend as the played
    // hand (game_set_card_played_hand_final_position), so both rows widen
    // together instead of the scored row staying a tight cluster once the
    // cards are finally spread out.
    const float max_pitch = 78.0f;
    const float span = frame.span;
    float pitch = CARD_WIDTH + gap;
    if (count > 1) {
        float natural = pitch;
        float stretched = (span - CARD_WIDTH) / (float)(count - 1);
        if (stretched > max_pitch)
            stretched = max_pitch;
        float room = (stretched - natural) / (span - CARD_WIDTH - natural);
        if (room < 0.0f)
            room = 0.0f;
        if (room > 1.0f)
            room = 1.0f;
        pitch = natural + (stretched - natural) * room;
        if ((count - 1) * pitch + CARD_WIDTH > span)
            pitch = (span - CARD_WIDTH) / (float)(count - 1);
    }
    float row_w = (count - 1) * pitch + CARD_WIDTH;
    // #1827: same half-card correction as the played row above — final_x is the
    // card's left edge, so centring the bounding box left the fanned scored row
    // 17px left of the play-area centre.
    float start_x = center_x - row_w / 2.0f + CARD_WIDTH / 2.0f;

    for (int i = 0; i < count; i++) {
        struct Card *card = g_game_state.played_hand.cards[i];
        card->draw.initial_x = card->draw.x;
        card->draw.initial_y = card->draw.y;
        card->draw.final_x = start_x + i * pitch;
        // #1769: only the scoring cards belong in the scored row. This
        // function used to send *every* played card up to row_y, so the
        // whole hand rose into the score zone together and stayed there for
        // the count — the player saw the entire row lift rather than the
        // scoring cards stepping up one at a time. Non-scoring cards now
        // stay where the played-hand row put them (the table's played band), so
        // the row reads as: hand laid on the table, scoring cards lifted into
        // the score zone, the rest left alone.
        card->draw.final_y = card->selected ? row_y : frame.rest_y;

        // #1769: the PSP-172 dim of non-scoring cards is gone here too, not
        // just in the score coroutine. It was re-applied on every call to
        // this function, so removing the other copy left the scored row still
        // greying its non-scoring cards — motion order is the separator now.
        card->draw.alpha = 1.0f;

        // PSP-172: 6-degree fan angle (up from 3) for visible displacement.
        // #1769: only the scoring cards fan — a card left down on the table
        // is not in the score row, so rotating it just tilted the played hand
        // for no reason and made the two groups read as one tilted mass.
        float angle_deg = card->selected ? (i - (count - 1) * 0.5f) * 6.0f : 0.0f;
        card->draw.angle = angle_deg * (M_PI / 180.0f);
    }
}

void game_move_selected_cards_to_played_cards() {
    // #2933: reference play_cards_from_highlighted clears forced_selection on
    // every playing card at play start (state_events.lua:459-461).
    for (int i = 0; i < g_game_state.full_deck.card_count; i++)
        g_game_state.full_deck.cards[i]->forced_selection = false;
    struct Card *new_hand[MAX_CARDS];
    int count = 0;
    g_game_state.played_hand.card_count = 0;
    for (int i = 0; i < g_game_state.hand.card_count; i++) {
        if (g_game_state.hand.cards[i]->selected) {
            g_game_state.hand.cards[i]->selected = false;
            g_game_state.played_hand.cards[g_game_state.played_hand.card_count++] = g_game_state.hand.cards[i];
        } else {
            new_hand[count++] = g_game_state.hand.cards[i];
        }
    }

    g_game_state.scoring.selected_cards_count = 0;
    for (int i = 0; i < count; i++) {
        g_game_state.hand.cards[i] = new_hand[i];
    }
    g_game_state.hand.card_count = count;

    int hand_idx = g_game_state.scoring.current_poker_hand;
    const char *hand_str = (hand_idx >= 0 && hand_idx < GAME_POKER_HAND_COUNT) ? g_poker_hand_names[hand_idx] : "?";
    debug_log_scoring("play_cards", g_game_state.scoring.current_base_chips, g_game_state.scoring.current_base_mult,
                      g_game_state.scoring.score, hand_str, g_game_state.scoring.current_hands,
                      g_game_state.scoring.current_discards);
#ifdef PSP_LATRO_QA_INPUT
    // #1509: a played hand is the burst the frame log has to measure, and scoring
    // never moves sub_stage (only beating the blind does) — so without this the
    // headless case harness, which reads only the marker channel, cannot tell a
    // hand that scored from one that never left the pick-hand screen.
    qa_log_line("[QA_HAND] played hand=%s chips=%d mult=%d score=%d\n", hand_str,
                (int)g_game_state.scoring.current_base_chips, (int)g_game_state.scoring.current_base_mult,
                (int)g_game_state.scoring.score);
#endif
}

void game_set_scoring_cards_in_played_hand() {
    int scoring_cards[5];
    int scoring_card_count = 0;

    struct Card *cards[5];
    int card_count = g_game_state.played_hand.card_count > 5 ? 5 : g_game_state.played_hand.card_count;
    for (int i = 0; i < card_count; i++) {
        cards[i] = g_game_state.played_hand.cards[i];
    }

    g_game_state.scoring.current_poker_hand =
        game_get_selected_poker_hand(cards, card_count, scoring_cards, &scoring_card_count);
    if (g_game_state.scoring.current_poker_hand != GAME_POKER_HAND_NONE)
        g_game_state.scoring.last_poker_hand = g_game_state.scoring.current_poker_hand;
    if (game_util_has_joker_type(JOKER_TYPE_SPLASH)) {
        for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
            g_game_state.played_hand.cards[i]->selected = true;
        }
        g_game_state.scoring.scoring_card_count = g_game_state.played_hand.card_count;
    } else {
        for (int i = 0; i < scoring_card_count; i++) {
            g_game_state.played_hand.cards[scoring_cards[i]]->selected = true;
        }
        // #2934: Stone cards are pure bonus cards — every Stone in the played
        // hand is appended to the scoring hand (state_events.lua:580-599).
        for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
            struct Card *card = g_game_state.played_hand.cards[i];
            if (card_is_stone(card) && !card->selected && scoring_card_count < 5) {
                card->selected = true;
                scoring_card_count++;
            }
        }
        g_game_state.scoring.scoring_card_count = scoring_card_count;
    }

    // Challenge: debuff played cards
    if (g_game_state.modifiers.challenge_active) {
        for (int r = 0; r < 8 && g_game_state.modifiers.challenge_rules[r].id >= 0; r++) {
            if (g_game_state.modifiers.challenge_rules[r].id == CHALLENGE_RULE_DEBUFF_PLAYED_CARDS) {
                for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
                    if (g_game_state.played_hand.cards[i]->selected)
                        g_game_state.played_hand.cards[i]->debuffed = true;
                }
                break;
            }
        }
    }
}

int game_cmp_sort_by_rank(const void *a, const void *b) {
    struct Card *ca = *(struct Card **)a;
    struct Card *cb = *(struct Card **)b;
    if (!ca || !cb)
        return ca ? -1 : cb ? 1 : 0;
    int rank_a = card_is_stone(ca) ? -1 : ca->rank;
    int rank_b = card_is_stone(cb) ? -1 : cb->rank;
    int suit_a = card_is_stone(ca) ? -1 : ca->suit;
    int suit_b = card_is_stone(cb) ? -1 : cb->suit;
    int r_a = (int)ca->draw.r;
    int r_b = (int)cb->draw.r;
    return (rank_a == rank_b ? (suit_a == suit_b ? r_b - r_a : suit_b - suit_a) : rank_b - rank_a);
}

void game_sort_hand_by_rank() {
    qsort(g_game_state.hand.cards, g_game_state.hand.card_count, sizeof(struct Card *), game_cmp_sort_by_rank);
}

int game_cmp_sort_by_suit(const void *a, const void *b) {
    struct Card *ca = *(struct Card **)a;
    struct Card *cb = *(struct Card **)b;
    if (!ca || !cb)
        return ca ? -1 : cb ? 1 : 0;
    int suit_a = card_is_stone(ca) ? -1 : ca->suit;
    int suit_b = card_is_stone(cb) ? -1 : cb->suit;
    int rank_a = card_is_stone(ca) ? -1 : ca->rank;
    int rank_b = card_is_stone(cb) ? -1 : cb->rank;
    int r_a = (int)ca->draw.r;
    int r_b = (int)cb->draw.r;
    return suit_a == suit_b ? (rank_a == rank_b ? r_b - r_a : rank_b - rank_a) : suit_b - suit_a;
}

void game_sort_hand_by_suit() {
    qsort(g_game_state.hand.cards, g_game_state.hand.card_count, sizeof(struct Card *), game_cmp_sort_by_suit);
}

void game_sort_hand() {
    switch (g_game_state.ui_anim.sort_criteria) {
    case SORT_CRITERIA_RANK:
        game_sort_hand_by_rank();
        break;
    case SORT_CRITERIA_SUIT:
        game_sort_hand_by_suit();
        break;
    }
}

void game_start_ingame() {
    // ponytail: only called from game_go_to_stage() which has already set
    // g_game_state.stage_state.stage. Direct stage assignment here was redundant and
    // bypassed prev-stage save when called standalone. Now the caller owns
    // stage mutation.

    // #2933: The Pillar reads `played_this_ante`, which the reference keeps
    // across Small/Big into the Boss blind and clears only after defeating the
    // Boss (state_events.lua:265-267). Do not clear it here.
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
    game_util_copy_deck(&g_game_state.full_deck, &g_game_state.current_deck);
    game_util_shuffle_deck(&g_game_state.current_deck);
    g_game_state.hand.card_count = 0;
    g_game_state.played_hand.card_count = 0;
    g_game_state.ui_anim.highlighted_item = 0;
    // ponytail: #642 — sidebar money reads g_shop_display_wealth, tweened by
    // ui_sidebar_money_tween_update() (#1591: shop, in-game and cashout now share
    // one track). Snap it so a round start never shows the previous round's
    // settled value while the first tween spins up.
    {
        extern float g_shop_display_wealth;
        g_shop_display_wealth = (float)g_game_state.economy.wealth;
    }
    g_game_state.scoring.selected_cards_count = 0;
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_NONE;
    g_game_state.scoring.score = 0;
    g_game_state.scoring.current_base_chips = 0;
    g_game_state.scoring.current_base_mult = 0;
    g_game_state.misc.show_highlighted_card = true;
    g_game_state.cashout.cash_out_value = 0;
    g_game_state.cashout.cash_out_blind = -1;
    g_game_state.cashout.cash_out_hands = -1;
    g_game_state.cashout.cash_out_discards = 0;
    g_game_state.cashout.cash_out_interest = -1;
    g_game_state.cashout.cash_out_jokers = -1;
    g_game_state.cashout.cash_out_rocket = 0;
    g_game_state.cashout.cash_out_golden = 0;
    g_game_state.cashout.cash_out_moon = 0;
    g_game_state.cashout.cash_out_satellite = 0;
    g_game_state.cashout.cash_out_done = false;
    g_game_state.run.round++;
    g_game_state.run.discards_used_in_round = 0;
    g_game_state.run.hands_played_in_round = 0;
    game_reset_round_hand_play_counts();
    game_util_reset_round_card_targets();
    g_game_state.score_number.show_score_number = false;
    g_game_state.score_number.y_offset = 0.0f;
    g_game_state.score_number.x_offset = 0.0f;

    game_util_reset_boss_round_state();
    // #2552: the cash-out overlay entry is owned by ui_cashout.c (20-frame
    // shared panel curve); this legacy field is no longer a visual driver.
    g_game_state.misc.cash_out_panel_y = 100.0f;

    g_game_state.misc.moving_card = false;

    g_game_state.scoring.current_hands = game_util_get_hands();
    g_game_state.scoring.current_discards = game_util_get_discards();

    // #2933: reference new_round -> Blind:set_blind (state_events.lua:290-337).
    // Boss start-of-blind rules run here, after the counters are reset and
    // before setting_blind jokers (Burglar below). Applying them at blind
    // selection was wrong for rerolls and for Chicot's disable/restore.
    if (game_util_active_boss() >= 0)
        game_apply_boss_effect(game_util_active_boss());

    // #2927: Burglar triggers at setting_blind (reference card.lua:2524-2529):
    // +3 hands and clear discards. This must run AFTER the round reset above,
    // which used to overwrite automated_event_select_blind's +3. Reference
    // order: new_round resets counters + blind effects, then setting_blind
    // jokers apply (state_events.lua:290-337). Each copy stacks +3.
    for (int j = 0; j < g_game_state.jokers.joker_count; j++) {
        if (game_util_get_joker_type(j) == JOKER_TYPE_BURGLAR && !game_util_is_joker_debuffed(&g_game_state.boss, j)) {
            g_game_state.scoring.current_hands += 3;
            g_game_state.scoring.current_discards = 0;
        }
    }

    // #2927: Castle's per-round suit (reference reset_castle_card,
    // common_events.lua:2312-2323, called from new_round): a random non-Stone
    // card's suit from the full deck, Spades if none.
    {
        int valid = 0;
        for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
            if (g_game_state.full_deck.cards[i]->enhancement != CARD_ENHANCEMENT_STONE)
                valid++;
        }
        int suit = CARD_SUIT_SPADES;
        if (valid > 0) {
            int pick = game_util_rand(0, valid - 1);
            for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
                struct Card *c = g_game_state.full_deck.cards[i];
                if (c->enhancement == CARD_ENHANCEMENT_STONE)
                    continue;
                if (pick-- == 0) {
                    suit = c->suit;
                    break;
                }
            }
        }
        g_game_state.modifiers.castle_suit = suit;
    }

    // #2562: the hand's rest position is the table region's band, not DRAW_HAND_Y.
    game_set_hand_y(PANEL_HAND_Y_CHOOSING);

    // Challenge: apply per-round effects
    if (g_game_state.modifiers.challenge_active) {
        // Eternal ante: make all jokers eternal at ante N
        if (g_game_state.modifiers.challenge_eternal_ante > 0 &&
            g_game_state.run.ante >= g_game_state.modifiers.challenge_eternal_ante) {
            for (int j = 0; j < g_game_state.jokers.joker_count; j++)
                g_game_state.jokers.jokers[j].eternal = true;
        }
        // Joker slots ante: expand slots at ante N
        if (g_game_state.modifiers.challenge_joker_slots_ante > 0 &&
            g_game_state.run.ante >= g_game_state.modifiers.challenge_joker_slots_ante) {
            if (g_game_state.economy.joker_slots < 5)
                g_game_state.economy.joker_slots = 5;
        }
    }

    // Reference update_draw_to_hand fires round_start_bonus tags (Juggle).
    tag_process_trigger(TAG_TRIGGER_ROUND_START);
    int draw_count = game_util_get_hand_size() - g_game_state.hand.card_count;
    if (draw_count < 0)
        draw_count = 0;

    // Challenge: minus hand size per X dollars
    if (g_game_state.modifiers.challenge_active) {
        for (int r = 0; r < 8 && g_game_state.modifiers.challenge_rules[r].id >= 0; r++) {
            if (g_game_state.modifiers.challenge_rules[r].id == CHALLENGE_RULE_MINUS_HAND_SIZE_PER_X) {
                int x_dollars = g_game_state.modifiers.challenge_rules[r].value;
                if (x_dollars > 0 && g_game_state.economy.wealth > 0) {
                    int reduction = g_game_state.economy.wealth / x_dollars;
                    draw_count -= reduction;
                    if (draw_count < 1)
                        draw_count = 1;
                }
                break;
            }
        }
    }

    if (draw_count > g_game_state.current_deck.card_count)
        draw_count = g_game_state.current_deck.card_count;
    automated_event_push(AUTOMATED_EVENT_DRAW, 1, draw_count);

    // Challenge: flipped cards
    if (g_game_state.modifiers.challenge_flipped_count > 0) {
        // Flipped cards applied after draw completes (in draw event handler)
        // For now, mark them — they'll be face-down when drawn
    }

    debug_log_stage_change(GAME_STAGE_INGAME, g_game_state.stage_state.sub_stage, 0,
                           g_game_state.stage_state.screen_layer, "ingame");
    debug_log_state_snapshot();
}

void game_init_full_deck() {
    int card_count = 0;
    for (int suit = 0; suit < 4; suit++) {
        for (int rank = 0; rank < 13; rank++) {
            g_game_state.all_cards.cards[card_count].rank = rank;
            g_game_state.all_cards.cards[card_count].suit = suit;
            g_game_state.all_cards.cards[card_count].extra_chips = 0;
            g_game_state.all_cards.cards[card_count].enhancement =
                CARD_ENHANCEMENT_NONE; // rand() % CARD_ENHANCEMENT_COUNT;
            g_game_state.all_cards.cards[card_count].edition = CARD_EDITION_BASE;
            g_game_state.all_cards.cards[card_count].seal = CARD_SEAL_NONE;
            g_game_state.all_cards.cards[card_count].debuffed = false;
            g_game_state.all_cards.cards[card_count].played_this_ante = false;
            g_game_state.all_cards.cards[card_count].forced_selection = false;
            g_game_state.all_cards.cards[card_count].facing = false;
            game_init_draw_object(&(g_game_state.all_cards.cards[card_count].draw));
            g_game_state.full_deck.cards[card_count] = &(g_game_state.all_cards.cards[card_count]);
            card_count++;
        }
    }

    g_game_state.all_cards.card_count = card_count;
    g_game_state.full_deck.card_count = card_count;

    // Seed cached deck counts (O(n) once at init, avoids O(n) per frame in hints)
    g_game_state.modifiers.full_deck_nine_count = 0;
    g_game_state.modifiers.full_deck_stone_count = 0;
    g_game_state.modifiers.full_deck_steel_count = 0;
    for (int i = 0; i < card_count; i++) {
        struct Card *c = g_game_state.full_deck.cards[i];
        if (c->rank == CARD_RANK_9 && c->enhancement != CARD_ENHANCEMENT_STONE)
            g_game_state.modifiers.full_deck_nine_count++;
        if (card_is_stone(c))
            g_game_state.modifiers.full_deck_stone_count++;
        if (card_is_steel(c))
            g_game_state.modifiers.full_deck_steel_count++;
    }
}

void game_start_shop(bool init);

void game_increment_played_poker_hand(int poker_hand) {
    g_game_state.stats.poker_hands_played[poker_hand]++;
    g_game_state.boss.round_hand_play_count[poker_hand]++;
    if (g_game_state.stats.poker_hands_played[poker_hand] >
        g_game_state.stats.poker_hands_played[g_game_state.stats.most_played_poker_hand]) {
        g_game_state.stats.most_played_poker_hand = poker_hand;
    }
}

void game_reset_round_hand_play_counts() {
    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++)
        g_game_state.boss.round_hand_play_count[i] = 0;
}

void game_clear_boss_effects() {
    int boss = g_game_state.boss.current_boss;
    if (boss < 0)
        return;

    // #2933: Blind:defeat / set_blind(nil) cleanup. The Manacle's hand-size
    // delta is restored at defeat (blind.lua:341-343), unless Blind:disable
    // already restored it. Water/Needle only restored on disable; their normal
    // counters are reinitialised by the next new_round.
    if (boss == BOSS_TYPE_THE_MANACLE && g_game_state.boss_manacle_applied) {
        g_game_state.run.base_hand_size++;
        g_game_state.boss_manacle_applied = false;
    }
    g_game_state.boss_needle_hands_saved = 0;
    g_game_state.boss_water_discards_saved = 0;

    g_game_state.boss.current_boss = BOSS_TYPE_NONE;
    g_game_state.boss_disabled = false;
    g_game_state.boss.boss_triggered = false;
    g_game_state.boss.boss_last_hand_played = GAME_POKER_HAND_NONE;
    g_game_state.boss.boss_mouth_hand = -1;
    g_game_state.boss.boss_verdant_disabled = false;
    g_game_state.boss.boss_crimson_prepped = false;
    g_game_state.boss.boss_eclipse_prepped = false;
    g_game_state.boss.boss_fish_prepped = false;

    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++)
        g_game_state.boss.boss_eyes_used[i] = false;

    if (g_game_state.boss.boss_crimson_debuffed_joker >= 0 &&
        g_game_state.boss.boss_crimson_debuffed_joker < g_game_state.jokers.joker_count) // #2111
    {
        struct Joker *j = &g_game_state.jokers.jokers[g_game_state.boss.boss_crimson_debuffed_joker];
        j->draw.white_factor = 0.0f;
    }
    g_game_state.boss.boss_crimson_debuffed_joker = -1;

    if (g_game_state.boss.boss_eclipse_debuffed_1 >= 0 &&
        g_game_state.boss.boss_eclipse_debuffed_1 < g_game_state.jokers.joker_count) // #2111
        g_game_state.jokers.jokers[g_game_state.boss.boss_eclipse_debuffed_1].draw.white_factor = 0.0f;
    if (g_game_state.boss.boss_eclipse_debuffed_2 >= 0 &&
        g_game_state.boss.boss_eclipse_debuffed_2 < g_game_state.jokers.joker_count) // #2111
        g_game_state.jokers.jokers[g_game_state.boss.boss_eclipse_debuffed_2].draw.white_factor = 0.0f;
    g_game_state.boss.boss_eclipse_debuffed_1 = -1;
    g_game_state.boss.boss_eclipse_debuffed_2 = -1;

    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
        g_game_state.jokers.jokers[i].draw.white_factor = 0.0f;

    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        struct Card *c = g_game_state.full_deck.cards[i];
        c->debuffed = false;
        c->forced_selection = false;
        c->facing = false;
        c->played_this_ante = false; // #2933: reference clears after Boss defeat
    }
}

void game_boss_round_defeated(void) {
    if (g_game_state.run.blind != GAME_BLIND_BOSS || g_game_state.boss.current_boss < 0)
        return;
    game_util_update_most_played_poker_hand();
    game_clear_boss_effects();
}

void game_apply_boss_effect(int boss_type) {
    g_game_state.boss.current_boss = boss_type;
    g_game_state.boss_disabled = false;
    g_game_state.boss_manacle_applied = false;
    g_game_state.boss_needle_hands_saved = 0;
    g_game_state.boss_water_discards_saved = 0;
    g_game_state.boss.boss_triggered = false;
    g_game_state.boss.boss_verdant_disabled = false;
    g_game_state.boss.boss_crimson_debuffed_joker = -1;
    g_game_state.boss.boss_eclipse_debuffed_1 = -1;
    g_game_state.boss.boss_eclipse_debuffed_2 = -1;
    g_game_state.boss.boss_crimson_prepped = (boss_type == BOSS_TYPE_CRIMSON_HEART);
    g_game_state.boss.boss_fish_prepped = false;
    g_game_state.boss.boss_eclipse_prepped = false;
    if (g_game_state.boss.boss_most_played_hand <= GAME_POKER_HAND_NONE ||
        g_game_state.boss.boss_most_played_hand >= GAME_POKER_HAND_COUNT)
        g_game_state.boss.boss_most_played_hand = GAME_POKER_HAND_HIGH_CARD;
    if (boss_type < 0)
        return;

    // #2933: Blind:set_blind (blind.lua:78-216) state effects.
    switch (boss_type) {
    case BOSS_TYPE_THE_MANACLE:
        g_game_state.run.base_hand_size--;
        g_game_state.boss_manacle_applied = true;
        break;
    case BOSS_TYPE_THE_NEEDLE: {
        int total = game_util_get_hands();
        int sub = total > 1 ? total - 1 : 0;
        g_game_state.boss_needle_hands_saved = sub;
        g_game_state.scoring.current_hands = 1;
        break;
    }
    case BOSS_TYPE_THE_WATER:
        g_game_state.boss_water_discards_saved = g_game_state.scoring.current_discards;
        g_game_state.scoring.current_discards = 0;
        break;
    case BOSS_TYPE_AMBER_ACORN: {
        // blind.lua:190-205: if any Joker exists, flip ALL Jokers face down,
        // even a single one; shuffle 3x only when more than one.
        if (g_game_state.jokers.joker_count > 0) {
            if (g_game_state.jokers.joker_count > 1) {
                for (int s = 0; s < 3; s++) {
                    for (int i = g_game_state.jokers.joker_count - 1; i > 0; i--) {
                        int j = game_util_rand(0, i);
                        struct Joker tmp = g_game_state.jokers.jokers[i];
                        g_game_state.jokers.jokers[i] = g_game_state.jokers.jokers[j];
                        g_game_state.jokers.jokers[j] = tmp;
                    }
                }
            }
            for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
                struct Joker *j = &g_game_state.jokers.jokers[i];
                j->draw.initial_x = j->draw.x;
                j->draw.initial_y = j->draw.y;
                j->draw.white_factor = 1.0f; // face-down until hovered
            }
            if (g_game_state.jokers.joker_count > 1)
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, 10);
        }
        break;
    }
    default:
        break;
    }

    // blind.lua:207-213: debuff_card every playing card and joker.
    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        struct Card *card = g_game_state.full_deck.cards[i];
        card->debuffed = game_util_is_card_debuffed_by_boss(card, boss_type);
    }
    // Chicot's setting_blind / add_to_deck disables the boss after set_blind;
    // run Blind:disable() here so Water/Needle/Manacle restore and debuffs clear.
    if (game_util_boss_is_disabled())
        game_util_disable_boss();

    debug_log_boss("apply", g_game_state.boss.current_boss, game_util_get_boss_name(g_game_state.boss.current_boss),
                   g_game_state.run.blind);
}

// Open the next queued tag booster pack, if any. Returns true when it took
// over the stage (the caller must return without changing it).
static bool game_open_pending_tag_booster(void) {
    if (!g_game_state.modifiers.tag_booster_pending)
        return false;
    g_game_state.modifiers.tag_booster_pending = false;

    // Set up booster pack
    g_game_state.shop.opened_booster.type = g_game_state.modifiers.tag_booster_type;
    g_game_state.shop.opened_booster.size = g_game_state.modifiers.tag_booster_size;

    // Go to shop booster substage (UI builds lazily in screen/shop.c)
    // After booster completes, tag_booster_return_to_blinds flag routes back to BLINDS
    // ponytail: was direct g_game_state write; now goes through game_go_to_stage
    // so old UI tree is cleaned up and screen_layer is computed.
    if (g_game_state.shop.opened_booster.type == BOOSTER_PACK_TYPE_ARCANA ||
        g_game_state.shop.opened_booster.type == BOOSTER_PACK_TYPE_SPECTRAL) {
        game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_HAND);
    } else {
        game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND);
    }
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
    return true;
}

void game_go_to_next_blind() {
    particles_reset();
    g_game_state.run.blind++;
    if (g_game_state.run.blind > GAME_BLIND_BOSS) {
        g_game_state.run.blind = GAME_BLIND_SMALL;
        g_game_state.run.ante++;
        if (g_game_state.modifiers.challenge_active)
            g_game_state.modifiers.challenge_inflation_counter++;
        // Pick boss for this ante immediately (so name shows on boss card from start)
        // Effects are applied later when reaching the boss blind position.
        game_clear_boss_effects();
        g_game_state.boss.current_boss = game_util_pick_boss_blind(g_game_state.run.ante);
        // #2751: a new ante's row is untouched — without this, the previous
        // ante's DEFEATED/SKIPPED values survive the wrap under Small's card.
        for (int i = 0; i < GAME_BLIND_COUNT; i++)
            g_game_state.blind_states[i] = BLIND_STATE_UPCOMING;
        // Reset rerolls for the new ante
        if (VOUCHER_HAS_PLUS(VOUCHER_TYPE_DIRECTORS_CUT))
            g_game_state.boss.boss_rerolls_remaining = 99;
        else
            g_game_state.boss.boss_rerolls_remaining =
                (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_DIRECTORS_CUT)) ? 1 : 0;
        // Reference: Small/Big tags are chosen once per ante (after the boss
        // is defeated), not re-rolled on every blind advance.
        tag_assign_blind_tags();
    }

    // #2751: the row's states follow the advance. Called after the increment
    // (and after the ante wrap, which puts the row back to Small) so the blind
    // the player is about to choose is SELECT in the same frame the screen reads
    // it, and a new ante's row starts clean.
    game_blind_states_refresh();

    // Check for pending tag booster (NEW_BLIND trigger). A skip already fired
    // its tag triggers, so check this first to avoid re-processing peers.
    if (game_open_pending_tag_booster())
        return;

    // Reference update_blind_select fires immediate and new_blind_choice tags
    // whenever blind select is entered (button_callbacks.lua:2715-2720,
    // game.lua:3276-3281).
    tag_process_trigger(TAG_TRIGGER_IMMEDIATE);
    tag_process_trigger(TAG_TRIGGER_NEW_BLIND);
    if (game_open_pending_tag_booster())
        return;

    // No pending booster — go to blind select
    // ponytail: was direct g_game_state write; now goes through game_go_to_stage.
    game_go_to_stage(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT);
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    // game_go_to_stage handles stage_change logging; only log boss here.
    debug_log_boss("blind_advance", g_game_state.boss.current_boss,
                   game_util_get_boss_name(g_game_state.boss.current_boss), g_game_state.run.blind);
}

void game_remove_card_from_played_hand(int index) {
    if (index < 0 || index >= g_game_state.played_hand.card_count)
        return;

    if (g_game_state.played_hand.cards[index]->selected) {
        g_game_state.scoring.scoring_card_count--;
    }

    for (int i = index + 1; i < g_game_state.played_hand.card_count; i++) {
        g_game_state.played_hand.cards[i - 1] = g_game_state.played_hand.cards[i];
    }
    g_game_state.played_hand.card_count--;
}

void game_remove_card_from_full_deck(struct Card *card) {
    bool found = false;
    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        if (card == g_game_state.full_deck.cards[i]) {
            found = true;
        }

        if (found && i < g_game_state.full_deck.card_count - 1) {
            g_game_state.full_deck.cards[i] = g_game_state.full_deck.cards[i + 1];
        }
    }

    if (found) {
        g_game_state.full_deck.card_count--;
        // Update cached deck counts (O(1) incremental decrement)
        if (card->rank == CARD_RANK_9 && card->enhancement != CARD_ENHANCEMENT_STONE)
            g_game_state.modifiers.full_deck_nine_count--;
        if (card_is_stone(card))
            g_game_state.modifiers.full_deck_stone_count--;
        if (card_is_steel(card))
            g_game_state.modifiers.full_deck_steel_count--;
    }
}

// #2929: reference Card:new sets G.GAME.used_jokers for every created card
// and Card:remove clears it once no owned Joker/Consumable holds that center.
// The used set is therefore the live ownership + active shop/pack set, not a
// permanent ever-seen history: derive the masks from active locations so a
// sold/used/rerolled card immediately returns to the pool (Showman bypasses
// the cull inside the pool selection).
void game_refresh_used_masks(void) {
    g_game_state.used_tarot_mask = 0;
    g_game_state.used_planet_mask = 0;
    memset(g_game_state.used_joker_mask, 0, sizeof(g_game_state.used_joker_mask));

    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        int jt = g_game_state.jokers.jokers[i].type;
        if (jt >= 0 && jt < JOKER_TYPE_COUNT)
            g_game_state.used_joker_mask[jt / 32] |= (1u << (jt % 32));
    }
    for (int i = 0; i < g_game_state.consumables.item_count; i++) {
        struct ConsumableItem *it = &g_game_state.consumables.items[i];
        if (it->type == ITEM_TYPE_TAROT && it->tarot.type < TAROT_TYPE_COUNT)
            g_game_state.used_tarot_mask |= (1u << it->tarot.type);
        else if (it->type == ITEM_TYPE_PLANET && it->planet.type < PLANET_TYPE_COUNT)
            g_game_state.used_planet_mask |= (1u << it->planet.type);
    }

    bool in_shop_stage = (g_game_state.stage_state.stage == GAME_STAGE_SHOP);
    bool pack_open = in_shop_stage && (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND ||
                                       g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND);
    for (int pass = 0; pass < 2; pass++) {
        if ((pass == 0 && !in_shop_stage) || (pass == 1 && !pack_open))
            continue;
        struct Item *items = (pass == 0) ? g_game_state.shop.items : g_game_state.shop.booster_items;
        for (int i = 0; i < MAX_ITEM_TYPES; i++) {
            struct Item *it = &items[i];
            if (!it->available)
                continue;
            if (it->type == ITEM_TYPE_JOKER) {
                int jt = it->info.joker.type;
                if (jt >= 0 && jt < JOKER_TYPE_COUNT)
                    g_game_state.used_joker_mask[jt / 32] |= (1u << (jt % 32));
            } else if (it->type == ITEM_TYPE_TAROT) {
                int tt = it->info.tarot.type;
                if (tt >= 0 && tt < TAROT_TYPE_COUNT)
                    g_game_state.used_tarot_mask |= (1u << tt);
            } else if (it->type == ITEM_TYPE_PLANET) {
                int pt = it->info.planet.type;
                if (pt >= 0 && pt < PLANET_TYPE_COUNT)
                    g_game_state.used_planet_mask |= (1u << pt);
            }
        }
    }
}

void game_refresh_full_deck_counts(void) {
    g_game_state.modifiers.full_deck_nine_count = 0;
    g_game_state.modifiers.full_deck_stone_count = 0;
    g_game_state.modifiers.full_deck_steel_count = 0;
    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        struct Card *c = g_game_state.full_deck.cards[i];
        if (c->rank == CARD_RANK_9 && c->enhancement != CARD_ENHANCEMENT_STONE)
            g_game_state.modifiers.full_deck_nine_count++;
        if (card_is_stone(c))
            g_game_state.modifiers.full_deck_stone_count++;
        if (card_is_steel(c))
            g_game_state.modifiers.full_deck_steel_count++;
    }
}

void game_init_draw_object(struct DrawObject *draw) {
    draw->alpha = 1.0f;
    draw->angle = 0.0f;
    draw->scale = 1.0f;
    draw->white_factor = 0.0f;
    draw->dissolve = 0.0f;
    draw->r = cosmetic_random_float(0.0f, 1000.0f); // idle-wobble phase, cosmetic (#853)
    draw->draw_spring.value = 1.0f;
    draw->draw_spring.velocity = 0.0f;
    draw->draw_spring.target = 1.0f;
    draw->draw_spring.tension = 800.0f; // Quick snap (~50ms) with minimal overshoot
    draw->draw_spring.damping = 0.90f;  // Higher damping kills bounce while keeping snap
    draw->y_offset_spring.value = 0.0f;
    draw->y_offset_spring.velocity = 0.0f;
    draw->y_offset_spring.target = 0.0f;
    draw->y_offset_spring.tension = 800.0f; // Quick snap (~50ms) with minimal overshoot
    draw->y_offset_spring.damping = 0.90f;  // Higher damping kills bounce while keeping snap
    draw->juice_scale = 1.0f;               // neutral — no juice until EVENT_JUICE writes it
    draw->juice_angle = 0.0f;
    // #2474: motion channels — a recycled DrawObject must not inherit a
    // half-finished pop/flip/burn (a dissolve-out leaves burn_scale at 0.6).
    draw->pop_scale = 1.0f;
    draw->flip_scale = 1.0f;
    draw->flip_angle = 0.0f;
    draw->burn_scale = 1.0f;
    draw->shake_angle = 0.0f;
    draw->exit_scale = 1.0f;
    draw->exit_scale_active = false;  // #2499: the exit channel is unset until armed
    draw->motion_owns_target = false; // #2499: the layout owns the target by default
    draw->spring_vx = 0.0f;           // #1010: movement-tween spring starts at rest
    draw->spring_vy = 0.0f;
    draw->spring_delay = 0; // PSP-174: no stagger by default
}

struct Card *game_set_new_card() {
    if (g_game_state.all_cards.card_count >= MAX_CARDS)
        return NULL;
    g_game_state.all_cards.card_count++;
    return &g_game_state.all_cards.cards[g_game_state.all_cards.card_count - 1];
}

void game_add_card_to_full_deck(struct Card *card) {
    if (g_game_state.full_deck.card_count >= MAX_CARDS)
        return;
    g_game_state.full_deck.cards[g_game_state.full_deck.card_count] = card;
    g_game_state.full_deck.card_count++;
    // Update cached deck counts (O(1) incremental, not O(n) per frame)
    if (card->rank == CARD_RANK_9 && card->enhancement != CARD_ENHANCEMENT_STONE)
        g_game_state.modifiers.full_deck_nine_count++;
    if (card_is_stone(card))
        g_game_state.modifiers.full_deck_stone_count++;
    if (card_is_steel(card))
        g_game_state.modifiers.full_deck_steel_count++;
    // Hologram: gain +0.25x mult per card added to the deck.
    // #2927 reference card.lua:2458-2463 / playing_card_joker_effects: every
    // copy triggers (and debuffed jokers do nothing); the loop used to stop
    // after the first Hologram.
    if (game_util_has_joker_type(JOKER_TYPE_HOLOGRAM)) {
        for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
            if (game_util_get_real_joker_type(i) == JOKER_TYPE_HOLOGRAM &&
                !game_util_is_joker_debuffed(&g_game_state.boss, i)) {
                int p = game_util_get_joker_param(i);
                game_util_set_joker_param(i, p + 25); // +0.25x stored as +25
            }
        }
    }
}

void game_add_card_to_hand(struct Card *card) {
    if (g_game_state.hand.card_count >= MAX_CARDS)
        return;
    g_game_state.hand.cards[g_game_state.hand.card_count] = card;
    g_game_state.hand.card_count++;
}

void game_add_card_shuffled_to_current_deck(struct Card *card) {
    if (g_game_state.current_deck.card_count >= MAX_CARDS)
        return;
    g_game_state.current_deck.card_count++;
    int card_position = (int)(game_util_rng_next() % (uint32_t)g_game_state.current_deck.card_count);

    if (card_position < g_game_state.current_deck.card_count - 1) {
        for (int i = g_game_state.current_deck.card_count - 1; i > card_position; i--) {
            g_game_state.current_deck.cards[i] = g_game_state.current_deck.cards[i - 1];
        }
    }
    g_game_state.current_deck.cards[card_position] = card;
}

void game_set_object_off_screen(struct DrawObject *draw) {
    draw->initial_x = draw->x = (SCREEN_WIDTH - CARD_WIDTH) / 2.0f;
    draw->initial_y = draw->y = -CARD_HEIGHT;
}
