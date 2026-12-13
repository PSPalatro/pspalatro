/* Sustain-loop juice host test — #995 (joker_sustain.c).
 *
 * Checks (docs/animation-requirements.md §3 row 14, common_events.lua:1156-1163):
 *   (a) a qualifying joker kicks on activation, then re-juices every 0.8 s
 *       REAL (t=0.79 quiet, t=0.80 kicks, t=1.60 kicks again);
 *   (b) clean stop when the condition ends — no further kicks;
 *   (c) per-joker conditions: DNA (round's first hand unplayed), Trading Card
 *       (round's first discard unused), Loyalty Card + Invisible Joker
 *       (param1 == 0 = charged/ready);
 *   (d) non-qualifying jokers never sustain;
 *   (e) slot reuse (sell → compact → new occupant) clears stale state;
 *   (f) reduced_motion disarms everything (moveable.lua:251 gate); restoring
 *       re-arms with a fresh kick.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"
#include "joker_sustain.h"

extern struct Event g_events[MAX_EVENTS];

static bool juice_on(const struct DrawObject *draw)
{
    for (int i = 0; i < MAX_EVENTS; i++)
        if (g_events[i].active && g_events[i].type == EVENT_JUICE && g_events[i].draw == draw)
            return true;
    return false;
}

/* Run enough event frames to let any active juice kick complete and its slot
 * deactivate (duration 24 frames; the slot clears on the call where
 * current_time == duration, i.e. the 25th — entity_event.c:307-311). */
static void drain(void)
{
    for (int i = 0; i <= JUICE_DURATION_FRAMES; i++)
        event_run();
}

static struct Joker *add_joker(int slot, int type)
{
    struct Joker *j = &g_game_state.jokers.jokers[slot];
    memset(j, 0, sizeof(*j));
    j->type = (uint8_t)type;
    j->draw.scale = 1.0f;
    j->draw.juice_scale = 1.0f; // game_init_draw_object contract
    g_game_state.jokers.joker_count = slot + 1;
    return j;
}

int main(void)
{
    printf("── sustain-loop juice (#995) ──\n");

    memset(&g_game_state, 0, sizeof(g_game_state));
    g_settings.reduced_motion = false;
    event_init();

    /* (a)+(b) DNA: kick on activation, 0.8 s cadence, clean stop on first hand */
    {
        struct Joker *j = add_joker(0, JOKER_TYPE_DNA);
        joker_sustain_tick(0.0f);
        assert(juice_on(&j->draw));              /* activation kick */
        drain();

        joker_sustain_tick(0.79f);               /* before deadline → quiet */
        assert(!juice_on(&j->draw));
        joker_sustain_tick(0.80f);               /* deadline → re-juice */
        assert(juice_on(&j->draw));
        drain();
        joker_sustain_tick(1.60f);               /* next period */
        assert(juice_on(&j->draw));
        drain();
        joker_sustain_tick(2.39f);
        assert(!juice_on(&j->draw));
        joker_sustain_tick(2.40f);
        assert(juice_on(&j->draw));
        drain();

        g_game_state.run.hands_played_in_round = 1; /* first hand played */
        joker_sustain_tick(3.20f);               /* condition over → stop */
        assert(!juice_on(&j->draw));
        joker_sustain_tick(4.00f);
        assert(!juice_on(&j->draw));
        printf("PASS (a-b): DNA kicks on activation, re-juices every 0.8 s, stops after first hand\n");
    }

    /* (c) Trading Card: sustains while the round's first discard is unused */
    {
        g_game_state.run.hands_played_in_round = 0;
        g_game_state.run.discards_used_in_round = 0;
        struct Joker *j = add_joker(0, JOKER_TYPE_TRADING_CARD);
        joker_sustain_tick(0.0f);
        assert(juice_on(&j->draw));
        drain();
        g_game_state.run.discards_used_in_round = 1; /* first discard used */
        joker_sustain_tick(0.9f);
        assert(!juice_on(&j->draw));
        joker_sustain_tick(1.7f);
        assert(!juice_on(&j->draw));
        printf("PASS (c1): Trading Card sustains while first discard unused, stops after\n");
    }

    /* (c) Loyalty Card: sustains while charged (param1 == 0), not otherwise */
    {
        struct Joker *j = add_joker(0, JOKER_TYPE_LOYALTY_CARD);
        j->param1 = 5;                           /* counting down → quiet */
        joker_sustain_tick(0.0f);
        assert(!juice_on(&j->draw));
        joker_sustain_tick(0.9f);
        assert(!juice_on(&j->draw));
        j->param1 = 0;                           /* charged → sustains */
        joker_sustain_tick(1.0f);
        assert(juice_on(&j->draw));
        drain();
        joker_sustain_tick(1.8f);
        assert(juice_on(&j->draw));
        drain();
        j->param1 = 5;                           /* fired & reset → clean stop */
        joker_sustain_tick(2.6f);
        assert(!juice_on(&j->draw));
        printf("PASS (c2): Loyalty Card sustains while charged, stops on fire/reset\n");
    }

    /* (c) Invisible Joker: sustains while ready to copy (param1 == 0) */
    {
        struct Joker *j = add_joker(0, JOKER_TYPE_INVISIBLE_JOKER);
        j->param1 = 2;                           /* counting down → quiet */
        joker_sustain_tick(0.0f);
        assert(!juice_on(&j->draw));
        j->param1 = 0;                           /* ready → sustains until sold */
        joker_sustain_tick(0.1f);
        assert(juice_on(&j->draw));
        drain();
        joker_sustain_tick(1.0f);                /* 0.1+0.8 = 0.9000001 > 0.9f */
        assert(juice_on(&j->draw));
        drain();
        printf("PASS (c3): Invisible Joker sustains while ready to copy\n");
    }

    /* (d)+(e) plain jokers never sustain; slot reuse clears stale state */
    {
        struct Joker *j = add_joker(0, JOKER_TYPE_JOKER);
        joker_sustain_tick(0.0f);
        assert(!juice_on(&j->draw));
        joker_sustain_tick(4.0f);
        assert(!juice_on(&j->draw));

        add_joker(0, JOKER_TYPE_DNA);            /* DNA takes the slot → kicks */
        joker_sustain_tick(5.0f);
        assert(juice_on(&j->draw));
        drain();
        add_joker(0, JOKER_TYPE_JOKER);          /* plain joker back → stops */
        joker_sustain_tick(6.0f);
        assert(!juice_on(&j->draw));
        joker_sustain_tick(6.8f);
        assert(!juice_on(&j->draw));
        printf("PASS (d-e): non-qualifying quiet; slot reuse clears stale state\n");
    }

    /* (f) reduced_motion disarms; restoring re-arms with a fresh kick */
    {
        struct Joker *j = add_joker(0, JOKER_TYPE_DNA);
        g_settings.reduced_motion = true;
        joker_sustain_tick(7.0f);
        assert(!juice_on(&j->draw));
        joker_sustain_tick(7.9f);
        assert(!juice_on(&j->draw));
        g_settings.reduced_motion = false;
        joker_sustain_tick(8.0f);
        assert(juice_on(&j->draw));
        printf("PASS (f): reduced_motion disarms; re-arms with fresh kick on restore\n");
    }

    printf("OK: sustain-loop juice\n");
    return 0;
}
