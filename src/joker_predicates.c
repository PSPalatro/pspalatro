#include "global.h"
#include "auto_event_macros.h"
#include "events_joker_table.h"

// ponytail: predicate dispatch for all table-driven jokers.
// Card may be NULL for global predicates (JP_FIRST_SCORING, JP_GLOBAL_HANDS_EQ_0).
bool joker_eval_predicate(const struct JokerEffect *eff, struct Card *card, int joker_idx)
{
    switch (eff->predicate)
    {
        case JP_NONE:
            return true;
        case JP_CARD_SUIT:
            // #2138: raw `card->suit` skipped the two rules the helper implements —
            // a Wild card counts as every suit, and Smeared Joker makes
            // Hearts/Diamonds and Clubs/Spades match. Every hand-written suit
            // joker in events_score.c already goes through game_util_is_card_suit();
            // this table-driven path was the only one reading the field.
            if (!card) return false;
            return game_util_is_card_suit(card, eff->pred_arg0);
        case JP_CARD_RANK:
            // #2308: same defect class as #2138, on the branch it did not reach.
            // A raw `card->rank` read pays a Stone card, which keeps its rank field
            // while enhancement == STONE. game_util_is_card_rank() owns the exclusion
            // and is what the hand-written rank paths (8 Ball, Wee, Idol, Shoot the
            // Moon) apply.
            if (!card) return false;
            return game_util_is_card_rank(card, eff->pred_arg0);
        case JP_CARD_FACE:
            // #2138: raw `rank >= CARD_RANK_JACK` paid on Stone cards, which the
            // reference treats as inert chip blocks. The helper also carries the
            // Pareidolia rule, so Scary Face follows the reference either way.
            if (!card) return false;
            return game_util_is_card_face(card);
        case JP_CARD_ACE:
            // #2308: a Stone Ace is not an Ace — route through the rank helper so
            // Scholar does not pay on it.
            if (!card) return false;
            return game_util_is_card_rank(card, CARD_RANK_ACE);
        case JP_CARD_EDITION:
            if (!card) return false;
            return card->edition == eff->pred_arg0;
        case JP_CARD_RANK_RANGE:
            // #2308: Stone has no rank, so it belongs to no range. Leads with the
            // same card_is_stone() primitive #2138 added to JP_RANK_BITMASK, matching
            // Wee Joker's hand-written range check in events_score.c.
            if (!card) return false;
            if (card_is_stone(card))
                return false;
            return card->rank >= eff->pred_arg0 && card->rank <= eff->pred_arg1;
        case JP_CARD_RANK_SET:
            // #2308: same Stone exclusion as JP_CARD_RANK_RANGE (Walkie Talkie).
            if (!card) return false;
            if (card_is_stone(card))
                return false;
            return (card->rank == eff->pred_arg0 || card->rank == eff->pred_arg1);
        case JP_RANK_BITMASK:
        {
            // #2138: no Stone guard, so a Stone 9 paid Odd Todd. Both
            // game_util_is_card_rank() and game_util_is_card_suit() lead with
            // card_is_stone(); this one did not.
            if (!card) return false;
            if (card_is_stone(card))
                return false;
            uint16_t mask = ((uint16_t)eff->pred_arg1 << 8) | eff->pred_arg0;
            return (mask & (1U << card->rank)) != 0;
        }
        case JP_FIRST_SCORING:
            return game_util_get_index_first_scoring_card() == AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD);
        case JP_GLOBAL_HANDS_EQ_0:
            return g_game_state.scoring.current_hands == 0;
        // ── Template B: hand-contains (NULL-card safe) ──
        case JP_HAND_PAIR:
            return game_util_played_hand_contains_pair();
        case JP_HAND_2PAIR:
            return game_util_played_hand_contains_two_pair();
        case JP_HAND_3OAK:
            return game_util_played_hand_contains_three_of_a_kind();
        case JP_HAND_4OAK:
            return game_util_played_hand_contains_four_of_a_kind();
        case JP_HAND_STRAIGHT:
            return game_util_played_hand_contains_straight();
        case JP_HAND_FLUSH:
            return game_util_played_hand_contains_flush();
        case JP_HAND_SCORING_FACE:
            return game_util_played_hand_contains_scoring_face();
        case JP_HAND_CARDS_LE_3:
            return g_game_state.played_hand.card_count <= 3;
        case JP_GLOBAL_DISCARDS_EQ_0:
            return g_game_state.scoring.current_discards == 0;
        case JP_GLOBAL_DISCARDS_GT_0:
            return g_game_state.scoring.current_discards > 0;
        case JP_UNCOMMON_COUNT:
        {
            int count = 0;
            for (int i = 0; i < g_game_state.jokers.joker_count; i++)
                if (i != joker_idx &&
                    g_joker_types[game_util_get_real_joker_type(i)].rarity == JOKER_RARITY_UNCOMMON)
                    count++;
            return count > 0;
        }
        // ── R1.5: Template C (Param-Scaled) ──
        case JP_PARAM_GT_0:
            return game_util_get_joker_param(joker_idx) > 0;
        // ── R1.5: Template D (Param-Threshold XMult) ──
        case JP_PARAM_GT_100:
        {
            int p = game_util_get_joker_param(joker_idx);
            if (eff->pred_arg0 == 1) p = g_game_state.jokers.jokers[joker_idx].repeat;
            return p > 100;
        }
        // ── R1.5: Template E (Deck-Count) ──
        case JP_DECK_SIZE:
            return g_game_state.current_deck.card_count > 0;
        case JP_DECK_HAS_STEEL:
        {
            int count = 0;
            for (int i = 0; i < g_game_state.full_deck.card_count; i++)
                if (card_is_steel(g_game_state.full_deck.cards[i]))
                    count++;
            return count > 0;
        }
        case JP_DECK_HAS_RANK:
        {
            int r = eff->pred_arg0;
            int count = 0;
            for (int i = 0; i < g_game_state.full_deck.card_count; i++)
                if (g_game_state.full_deck.cards[i]->rank == r &&
                    g_game_state.full_deck.cards[i]->enhancement != CARD_ENHANCEMENT_STONE)
                    count++;
            return count > 0;
        }
        case JP_DECK_HAS_ENHANCED:
        {
            // Driver's License (reference): X3 Mult if the full deck holds at
            // least 16 Enhanced cards — the unlock condition is the same 16.
            int count = 0;
            for (int i = 0; i < g_game_state.full_deck.card_count; i++)
                if (g_game_state.full_deck.cards[i]->enhancement != CARD_ENHANCEMENT_NONE)
                    count++;
            return count >= 16;
        }
        case JP_DECK_HAS_STONE:
        {
            int count = 0;
            for (int i = 0; i < g_game_state.full_deck.card_count; i++)
                if (card_is_stone(g_game_state.full_deck.cards[i]))
                    count++;
            return count > 0;
        }
        case JP_HAND_PLAYED_THIS_ROUND:
            return g_game_state.scoring.current_poker_hand != GAME_POKER_HAND_NONE &&
                   g_game_state.boss.round_hand_play_count[g_game_state.scoring.current_poker_hand] > 1;
        default:
            return false;
    }
}

