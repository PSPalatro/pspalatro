#pragma once
// card_render.h — shared card transform + overlay + unified entry point

// Compute draw rectangle from card's DrawObject (position, spring scale, oscillation).
// Used by both backend paths to determine where the card should render.
void card_get_draw_rect(const struct Card *card, float *x, float *y, float *w, float *h);

// Draw selection gold border + debuff red overlay + seal dot at given position/dimensions.
// Called by draw_card() after backend renders the card face.
void card_draw_overlays(const struct Card *card, float x, float y, float w, float h);

// Return ABGR32 color for a seal type, or 0 if no seal.
uint32_t seal_dot_color(int seal);

// ── Edition appearance (#920/#2875) ─────────────────────────────────────
// Card/joker editions are not drawn by every screen through draw_card():
// the owned joker rows and shop rails are direct draws. These helpers are
// the one edition rule those paths share with game_draw_joker().
// `begin`/`end` bracket the base card quad(s): Negative inverts the sprite
// through the PSP GE copy-inverted logic op (no-op on the host), while every
// other edition is handled by `overlay` after the base sprite.
void card_draw_edition_begin(int edition);
void card_draw_edition_end(int edition);
void card_draw_edition_overlay(const struct DrawObject *draw, int edition, float x, float y, float w, float h,
                               float angle);

// ── Standard card overlay helpers (#374 spec) ─────────────────────────
// Enhancement badge: 14×10 colored rect + abbreviation letter at top-right
void card_draw_enhancement_badge(float x, float y, float w, float h, int enhancement);
// Seal dot: 5×5 colored dot at bottom-left of card face
void card_draw_seal_dot_bl(float x, float y, float w, float h, int seal);
// Debuff overlay: semi-transparent red tint + static X (#999, card.lua:4529-4533)
void card_draw_debuff_overlay(float x, float y, float w, float h);
// Played/greyed overlay: semi-transparent grey quad over a card that has left
// the hand for the scored row (#999, 'played' shader card.lua:4535-4539).
void card_draw_played_overlay(float x, float y, float w, float h);
// True when the card is currently in the played row (g_game_state.played_hand).
bool card_is_in_played_hand(const struct Card *card);

// ── Standard joker overlay helpers (#375 spec) ─────────────────────────
// Rarity indicator dots at bottom-right (gray/blue/gold/red, 1-4 dots)
void joker_draw_rarity_dots(float x, float y, float w, float h, int rarity);
// Rarity badge texture (18×18 SVG circle) over the dots at bottom-right —
// no-op when the deployed texture is absent. #836
void joker_draw_rarity_badge(float x, float y, float w, float h, int rarity);
// Sell price "$X" at bottom of card
void joker_draw_sell_price(float x, float y, float w, float h, int price);
// #999: static ability sticker badges (eternal/perishable/rental) over a joker
// card. Draws every sticker present (jokers can carry multiple,
// card-modifiers.md:250); reference draws these unconditionally when present
// (card.lua:4480-4498).
void joker_draw_stickers(const struct Joker *joker, float x, float y, float w, float h, float angle, float alpha);
// #2943: earned win-stake sticker cell (0 = none) and its in-run draw
// (reference `sticker_run`, card.lua:4152-4154, 4499-4502). Gated by
// g_settings.run_stake_stickers.
int joker_win_sticker_cell(int joker_type);
void joker_draw_win_sticker(const struct Joker *joker, float x, float y, float w, float h, float angle, float alpha);

// Atlas-backed card body render (used by draw_card and scoring overlay).
// Renders enhancement, face/back, edition border, white-factor overlay.
// Pass draw_override to position at an explicit location (or NULL for card->draw).
void game_draw_card(struct Card *card, struct DrawObject *draw_override);

// Texture-phase split (#1245): body (enhancement + face + stone) and
// edition/white overlays (both TEX_ENHANCERS) draw separately so callers can
// batch all bodies before all overlays. game_draw_card() calls both in order.
void game_draw_card_body(struct Card *card, struct DrawObject *draw_override);
void game_draw_card_edition_white(struct Card *card, struct DrawObject *draw_override);
// Batch variant: TEX_ENHANCERS must already be bound (no per-card binds).
void game_draw_card_edition_white_nobind(struct Card *card, struct DrawObject *draw_override);

// Unified card rendering entry point.
// Computes position, picks backend, draws face + overlays.
void draw_card(const struct Card *card);
