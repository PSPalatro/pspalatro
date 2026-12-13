/* Hover feedback host test — #915 (focus-enter juice + paper sound + zoom).
 *
 * "Hover" on the PSP is the FOCUSED item (input_focused_zone +
 * highlighted_item). Checks:
 *   (a) focus-enter fires exactly ONE juice + one paper sound, and the juice
 *       is an EVENT_JUICE on the right DrawObject (pre-dip at init, kick
 *       tracks juice_scale_mod(0.02, t) at 60fps, other draws untouched);
 *   (b) the focus zoom constant is +5% (HOVER_ZOOM_SCALE = 1.05) and the
 *       resolver returns the focused item's draw while unfocused/empty zones
 *       return NULL;
 *   (c) focus move old→new fires once, no re-fire while focused, zone+item
 *       both tracked, reset forces a fire; reduced_motion skips the juice
 *       but the paper sound still plays (reference plays sound in hover).
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"
#include "hover_feedback.h"

#define NEAR(a, b) (fabsf((a) - (b)) < 1e-3f)

/* Strong symbols the weak stubs don't provide. */
struct DrawObject g_voucher_draw;

/* Strong audio_play_sfx — overrides the weak no-op stub to count calls. */
static int s_sfx_calls = 0;
static int s_last_sfx = -1;
static float s_last_vol = 0.0f;
void audio_play_sfx(int sfx_id, float volume)
{
    s_sfx_calls++;
    s_last_sfx = sfx_id;
    s_last_vol = volume;
}

static struct DrawObject make_draw(void)
{
    struct DrawObject d;
    memset(&d, 0, sizeof(d));
    d.scale = 1.0f;
    d.angle = 0.0f;
    d.juice_scale = 1.0f; // game_init_draw_object contract
    d.juice_angle = 0.0f;
    return d;
}

int main(void)
{
    printf("── hover feedback (#915) ──\n");

    g_settings.reduced_motion = false;
    event_init();
    hover_feedback_reset();
    s_sfx_calls = 0;

    /* (b) zoom constant + resolver */
    {
        assert(NEAR(HOVER_ZOOM_SCALE, 1.05f));
        assert(NEAR(HOVER_JUICE_AMOUNT, 0.05f));
        assert(NEAR(HOVER_JUICE_ROT, 0.03f));

        /* empty state → no focused draw anywhere */
        assert(hover_feedback_focused_draw(INPUT_FOCUSED_ZONE_SHOP_SINGLES, 0) == NULL);
        assert(hover_feedback_focused_draw(INPUT_FOCUSED_ZONE_JOKERS, 0) == NULL);
        assert(hover_feedback_focused_draw(INPUT_FOCUSED_ZONE_HAND, 0) == NULL); // out of scope
        assert(hover_feedback_focused_draw(INPUT_FOCUSED_ZONE_MENU, 0) == NULL); // buttons

        /* shop single → its info draw; voucher → g_voucher_draw */
        g_game_state.shop.total_items = 1;
        g_game_state.shop.items[0].available = true;
        struct DrawObject *item_draw = hover_feedback_focused_draw(INPUT_FOCUSED_ZONE_SHOP_SINGLES, 0);
        assert(item_draw == (struct DrawObject *)&g_game_state.shop.items[0].info);
        g_game_state.shop.voucher_available = true;
        assert(hover_feedback_focused_draw(INPUT_FOCUSED_ZONE_SHOP_VOUCHER, 0) == &g_voucher_draw);
        g_game_state.shop.voucher_available = false;
        assert(hover_feedback_focused_draw(INPUT_FOCUSED_ZONE_SHOP_VOUCHER, 0) == NULL);

        /* sold item → NULL (can't focus a sold card) */
        g_game_state.shop.items[0].available = false;
        assert(hover_feedback_focused_draw(INPUT_FOCUSED_ZONE_SHOP_SINGLES, 0) == NULL);
        g_game_state.shop.items[0].available = true;

        /* joker / consumable rails */
        g_game_state.jokers.joker_count = 1;
        g_game_state.jokers.jokers[0].draw = make_draw();
        assert(hover_feedback_focused_draw(INPUT_FOCUSED_ZONE_JOKERS, 0) == &g_game_state.jokers.jokers[0].draw);
        assert(hover_feedback_focused_draw(INPUT_FOCUSED_ZONE_JOKERS, 1) == NULL); // out of range
        g_game_state.consumables.item_count = 1;
        g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
        g_game_state.consumables.items[0].tarot.draw = make_draw();
        assert(hover_feedback_focused_draw(INPUT_FOCUSED_ZONE_CONSUMABLES, 0) ==
               &g_game_state.consumables.items[0].tarot.draw);

        /* booster pick items */
        g_game_state.shop.booster_total_items = 1;
        g_game_state.shop.booster_items[0].available = true;
        assert(hover_feedback_focused_draw(INPUT_FOCUSED_ZONE_BOOSTER_ITEMS, 0) ==
               (struct DrawObject *)&g_game_state.shop.booster_items[0].info);
        printf("PASS (b): HOVER_ZOOM_SCALE 1.05, resolver per zone, NULL on empty/out-of-scope\n");
    }

    /* (a)+(c) focus-enter: exactly one juice on the right draw + one sound;
     * move old→new fires once, no re-fire while focused */
    {
        struct DrawObject d = make_draw();
        struct DrawObject other = make_draw();
        g_game_state.shop.items[0].info.card.draw = d; // reuse shop slot 0

        /* enter shop singles item 0 (fresh screen) */
        hover_feedback_reset();
        int zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
        int item = 0;
        assert(hover_feedback_tick(zone, item) == true);
        hover_feedback_enter(hover_feedback_focused_draw(zone, item));
        assert(s_sfx_calls == 1);
        assert(s_last_sfx == SFX_PAPER);
        assert(NEAR(s_last_vol, 0.35f));
        struct DrawObject *hit = &g_game_state.shop.items[0].info.card.draw;
        /* pre-dip from the wrapper: amount 0.05 → scale_amt 0.02 → 1−0.6·0.02 */
        assert(NEAR(hit->juice_scale, 1.0f - 0.6f * 0.02f));
        assert(hit->juice_angle == 0.0f);
        assert(other.juice_scale == 1.0f && other.juice_angle == 0.0f); // untouched

        /* EVENT_JUICE lifecycle on the right draw: frame 0 keeps dip, then
         * the kick tracks juice_scale_mod(0.02, t) at 60fps */
        event_run(); /* func(0): dip preserved for one drawn frame */
        assert(NEAR(hit->juice_scale, 1.0f - 0.6f * 0.02f));
        event_run(); /* func(1): kick starts */
        float t = 1.0f / 60.0f;
        assert(NEAR(hit->juice_scale, 1.0f + juice_scale_mod(0.02f, t)));
        assert(NEAR(fabsf(hit->juice_angle), fabsf(2.0f * juice_rot_mod(0.012f, t))));
        for (int i = 0; i < 23; i++)
            event_run(); /* func(2..24) — func(24) hits t=0.4 → exact identity */
        assert(hit->juice_scale == 1.0f && hit->juice_angle == 0.0f); // completes, no drift
        printf("PASS (a): one EVENT_JUICE (0.05/0.03 → 0.02/±0.012) on the focused draw, one paper1 0.35\n");

        /* stay focused: no re-fire for many frames */
        for (int f = 0; f < 60; f++) {
            assert(hover_feedback_tick(zone, item) == false);
        }
        assert(s_sfx_calls == 1);
        printf("PASS (c1): no re-fire while focused (60 frames, sfx still 1)\n");

        /* move old→new: tick fires once; item 1 is absent (total_items=1) so
         * the resolver is NULL and the caller skips the enter — no sound */
        assert(hover_feedback_tick(zone, item + 1) == true);
        assert(hover_feedback_focused_draw(zone, item + 1) == NULL);
        assert(s_sfx_calls == 1);
        /* re-focus item 0 (focus changed back): fires once */
        assert(hover_feedback_tick(zone, item) == true);
        hover_feedback_enter(hover_feedback_focused_draw(zone, item));
        assert(s_sfx_calls == 2);
        assert(NEAR(g_game_state.shop.items[0].info.card.draw.juice_scale, 1.0f - 0.6f * 0.02f));
        event_init(); /* clear the fresh kick */
        g_game_state.shop.items[0].info.card.draw.juice_scale = 1.0f;
        printf("PASS (c2): move old→new fires once, NULL target skipped, re-focus fires again\n");

        /* zone change with the SAME item value must fire (zone is part of key) */
        assert(hover_feedback_tick(INPUT_FOCUSED_ZONE_JOKERS, item) == true);
        assert(hover_feedback_tick(INPUT_FOCUSED_ZONE_SHOP_SINGLES, item) == true);
        assert(hover_feedback_tick(INPUT_FOCUSED_ZONE_SHOP_SINGLES, item) == false);
        printf("PASS (c3): zone is part of the change key\n");

        /* reset forces a fire (stage switch → fresh hover-enter) */
        hover_feedback_reset();
        assert(hover_feedback_tick(zone, item) == true);
        assert(hover_feedback_tick(zone, item) == false);
        printf("PASS (c4): reset forces one fire\n");
    }

    /* reduced_motion: juice skipped (event_add_juice gate), sound still plays */
    {
        struct DrawObject d = make_draw();
        g_game_state.shop.items[0].info.card.draw = d;
        g_settings.reduced_motion = true;
        hover_feedback_reset();
        s_sfx_calls = 0;
        assert(hover_feedback_tick(INPUT_FOCUSED_ZONE_SHOP_SINGLES, 0) == true);
        hover_feedback_enter(hover_feedback_focused_draw(INPUT_FOCUSED_ZONE_SHOP_SINGLES, 0));
        assert(s_sfx_calls == 1);               /* sound unconditional (reference) */
        assert(d.juice_scale == 1.0f);          /* no kick under reduced_motion */
        g_settings.reduced_motion = false;
        printf("PASS (d): reduced_motion skips juice, keeps paper sound\n");
    }

    printf("OK: hover feedback\n");
    return 0;
}
