// Entity events

#include "global.h"

void event_init_move_card(int index);
void event_func_move_card(int index);
void event_init_arrange_cards(int index);
void event_func_arrange_cards(int index);
void event_init_show_number(int index);
void event_func_show_number(int index);
void event_init_shake(int index);
void event_func_shake(int index);
void event_init_pop(int index);
void event_func_pop(int index);
void event_init_pop_up_card(int index);
void event_func_pop_up_card(int index);
void event_init_flip_card(int index);
void event_func_flip_card(int index);
void event_init_juice(int index);
void event_func_juice(int index);
void event_init_interpolate_value(int index);
void event_func_interpolate_value(int index);
void event_init_dissolve(int index);
void event_func_dissolve(int index);
void event_init_explode(int index);
void event_func_explode(int index);
void event_init_shatter(int index);
void event_func_shatter(int index);
void move_springs_tick(float dt); // #1010: per-frame movement-spring pass

struct EventType
{
    int type;
    void (*init)(int);
    void (*func)(int);
} g_event_types[EVENT_TYPE_COUNT] = {
    {EVENT_MOVE_CARD, event_init_move_card, event_func_move_card},
    {EVENT_ARRANGE_CARDS, event_init_arrange_cards, event_func_arrange_cards},
    {EVENT_POP_UP_CARD, event_init_pop_up_card, event_func_pop_up_card},
    {EVENT_SHOW_NUMBER, event_init_show_number, event_func_show_number},
    {EVENT_SHAKE, event_init_shake, event_func_shake},
    {EVENT_INTERPOLATE_VALUE, event_init_interpolate_value, event_func_interpolate_value},
    {EVENT_POP, event_init_pop, event_func_pop},
    {EVENT_JUICE, event_init_juice, event_func_juice},
    {EVENT_DISSOLVE, event_init_dissolve, event_func_dissolve},
    {EVENT_EXPLODE, event_init_explode, event_func_explode},
    {EVENT_SHATTER, event_init_shatter, event_func_shatter},
    {EVENT_FLIP_CARD, event_init_flip_card, event_func_flip_card}};

// ponytail: scoring with 5 jokers queues ~30 events (enhancements, editions, joker effects)
// #856: cap lives in events_api.h; on overflow the oldest event is force-completed.

struct Event g_events[MAX_EVENTS];
static int g_event_count = 0;
// #856: insertion order, oldest-first eviction. #1061: unsigned — the
// comparison in event_get_empty_slot() must stay correct across the
// 2^32-insert wrap instead of a signed-overflow UB / wrong-oldest pick.
static unsigned int g_event_seq = 0;

void event_init(void) {
    for(int i = 0; i < MAX_EVENTS; i++)
    {
        g_events[i].active = false;
    }
    g_event_count = 0;
    g_event_seq = 0;
}

// #1061: run the completion logic the event's func would run at
// current_time == duration (restoring draw->juice_scale/juice_angle/alpha to
// identity, hiding the score floater, snapping interpolated values to
// end_value, ...), then free the slot. start_delay is consumed first — at
// natural completion it has always counted down to 0, so an evicted
// show-number must not skip its hide due to a remaining hold. Used by the
// force-eviction path when the queue overflows so evicted events can't leave
// stale visual state on recycled DrawObjects.
static void event_complete(int index)
{
    struct Event *event = &g_events[index];
    event->start_delay = 0;
    event->current_time = event->duration;
    if (g_event_types[event->type].func != NULL)
        g_event_types[event->type].func(index);
    event->active = false;
}

// #2131: the targeting fields an add function must clear when the event it
// queues does not carry a card_location/card_index of its own. event_add_*
// records a location only for the families that are addressed BY location;
// a family given a bare DrawObject* records none, so a recycled slot would
// otherwise hand it the previous event's joker (see event_slot_reset).
//
// Card locations start at 1, so 0 is a value no add path can ever mean — which
// is what makes it usable as "no location". -1 is the established "no card"
// sentinel (#1390) and is deliberately NOT used here.
#define EVENT_NO_CARD_LOCATION 0

// #2131: a slot is reused the moment its event stops being active, and
// event_get_empty_slot() assigns only `seq` — every other field survives from
// whatever event last occupied that slot. An event that records no location of
// its own would then inherit one, and event_refresh_draw() would re-point its
// draw at a joker it was never aimed at. Clearing the targeting fields here,
// at the single point a slot changes hands, closes that for every family
// instead of trusting each add function to remember.
static void event_slot_reset(int index)
{
    struct Event *event = &g_events[index];
    event->active = false;
    event->card_location = EVENT_NO_CARD_LOCATION;
    event->card_index = -1;
    event->draw = NULL;
    event->card = NULL;
}

// #2131: record the joker an event is aimed at, when the caller handed us a
// pointer into the rail rather than an index. game_remove_joker() shifts
// jokers[] left, so the pointer goes stale the moment the rail moves; naming
// the joker by index instead is what lets event_remove_joker_indexed() follow
// it. Returns -1 (and leaves the slot untouched) when the pointer is not a
// live joker's DrawObject -- a joker-array pointer the caller holds can still
// be one past the rail, and silently recording index 0 for it would aim the
// event at the wrong joker.
int event_bind_joker_draw(struct Event *event, struct DrawObject *draw)
{
    if (draw == NULL)
        return -1;
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        if (&g_game_state.jokers.jokers[i].draw == draw) {
            event->card_location = EVENT_CARD_LOCATION_JOKER;
            event->card_index = i;
            return i;
        }
    }
    return -1;
}

int event_get_empty_slot(void) {
    for(int i = 0; i < MAX_EVENTS; i++)
    {
        if (!g_events[i].active)
        {
            g_events[i].seq = g_event_seq++;
            event_slot_reset(i);
            return i;
        }
    }

    // Queue full (#856): force-complete the oldest active event instead of
    // silently dropping the new one. Runs the event's own completion logic
    // first (#1061) so eviction matches a natural finish — no stale
    // juice_scale/juice_angle/alpha on a recycled DrawObject, no score
    // floater left visible. The unsigned seq comparison is wrap-safe.
    int oldest = -1;
    for(int i = 0; i < MAX_EVENTS; i++)
    {
        if (g_events[i].active && (oldest < 0 || g_events[i].seq < g_events[oldest].seq))
            oldest = i;
    }
    if (oldest >= 0)
    {
        DEBUG_PRINTF("event: queue full — force-completing oldest event (slot %d, type %d)\n",
                     oldest, g_events[oldest].type);
        event_complete(oldest);   // #1061: completion side-effects before reuse
        g_events[oldest].seq = g_event_seq++;
        event_slot_reset(oldest);
        return oldest;
    }

    // No slots available
    DEBUG_PRINTF("ERROR: No slots available for new event (MAX_EVENTS=%d)\n", MAX_EVENTS);
    return -1;
}

int event_add(int type, int sub_type, int card_location, int card_index, float position_x, float position_y, int duration)
{
    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = type;
        g_events[i].sub_type = sub_type;
        g_events[i].card_location = card_location;
        g_events[i].card_index = card_index;
        g_events[i].position.x = position_x;
        g_events[i].position.y = position_y;
        g_events[i].duration = duration;
        g_events[i].current_time = 0;

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

int event_add_show_number(double number, int card_index, int card_location, int number_type, int duration)
{
    // Cap: skip if 5+ floaters already active (screen gets illegible)
    int active = 0;
    for (int _ei = 0; _ei < MAX_EVENTS; _ei++)
        if (g_events[_ei].active && g_events[_ei].type == EVENT_SHOW_NUMBER)
            if (++active >= 5) return -1;

    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = EVENT_SHOW_NUMBER;
        g_events[i].sub_type = number_type;
        g_events[i].card_location = card_location;
        g_events[i].card_index = card_index;
        g_events[i].duration = duration;
        g_events[i].number = number;
        g_events[i].current_time = 0;

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

int event_add_show_number_joker(double number, int joker_index, int number_type, int duration)
{
    // Cap: skip if 5+ floaters already active
    int active = 0;
    for (int _ei = 0; _ei < MAX_EVENTS; _ei++)
        if (g_events[_ei].active && g_events[_ei].type == EVENT_SHOW_NUMBER)
            if (++active >= 5) return -1;

    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = EVENT_SHOW_NUMBER;
        g_events[i].sub_type = number_type;
        g_events[i].card_location = EVENT_CARD_LOCATION_JOKER;
        g_events[i].card_index = joker_index;
        g_events[i].duration = duration;
        g_events[i].number = number;
        g_events[i].current_time = 0;

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

int event_add_shake_joker(int joker_index, int duration)
{
    // #2122: reject an index that does not name a joker in the rail, the way
    // the other event_add_* paths already return -1 on failure.
    if (joker_index < 0 || joker_index >= g_game_state.jokers.joker_count)
        return -1;

    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = EVENT_SHAKE;
        g_events[i].card_location = EVENT_CARD_LOCATION_JOKER;
        g_events[i].card_index = joker_index;
        g_events[i].duration = duration;
        g_events[i].current_time = 0;
        g_events[i].draw = &g_game_state.jokers.jokers[joker_index].draw;

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

int event_add_shake_item(struct DrawObject *draw, int duration)
{
    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = EVENT_SHAKE;
        g_events[i].duration = duration;
        g_events[i].current_time = 0;
        g_events[i].draw = draw;
        // #2131: name the joker by index when that is what this is, so the rail
        // can shift underneath it without the event going stale.
        event_bind_joker_draw(&g_events[i], draw);

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

int event_add_pop_joker(int joker_index, int duration)
{
    // #2122: bound the index, and record card_location/card_index so the
    // running event can re-resolve its draw after the rail shifts underneath
    // it. event_add_pop_item takes a bare pointer and cannot express that.
    if (joker_index < 0 || joker_index >= g_game_state.jokers.joker_count)
        return -1;

    int i = event_add_pop_item(&g_game_state.jokers.jokers[joker_index].draw, duration);
    if (i != -1) {
        g_events[i].card_location = EVENT_CARD_LOCATION_JOKER;
        g_events[i].card_index = joker_index;
    }
    return i;
}

int event_add_pop_item(struct DrawObject *draw, int duration)
{
    if (draw == NULL) return -1;

    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = EVENT_POP;
        g_events[i].duration = duration;
        g_events[i].current_time = 0;
        g_events[i].draw = draw;
        // #2131: as above — a POP ITEM aimed at a joker still needs the index.
        event_bind_joker_draw(&g_events[i], draw);

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

int event_add_interpolate_value(float *value, float start_y, float end_y, int duration)
{
    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = EVENT_INTERPOLATE_VALUE;
        g_events[i].value_pointer = value;
        g_events[i].start_value = start_y;
        g_events[i].end_value = end_y;
        g_events[i].duration = duration;
        g_events[i].current_time = 0;

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

// #841: flip on use — EVENT_POP_UP_CARD (§3, card.lua use flow). The card
// turns edge-on and back (scale 1→0.15→1, sinusoidal) while sweeping 360°,
// reading as a flip-over pop. Fixed ~16-frame (0.27 s) duration; completes
// inside the 20-frame use-flow wait, before the dissolve consumes the card.
// No-op under reduced_motion (same gate as juice/dissolve).

#define POP_UP_CARD_FRAMES 16

int event_add_pop_up_card(struct DrawObject *draw)
{
    if (draw == NULL) return -1;
    if (g_settings.reduced_motion) return -1;

    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = EVENT_POP_UP_CARD;
        g_events[i].duration = POP_UP_CARD_FRAMES;
        g_events[i].current_time = 0;
        g_events[i].draw = draw;
        event_bind_joker_draw(&g_events[i], draw);

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

// #1596: flip-on-reveal — the deal. See events_api.h for the reference shape.
// The card is already face-down when this is called; the event carries it so
// the face can swap at the pinch minimum, and it is left face-up on every exit
// path (completion, eviction through event_complete, reduced_motion, a full
// queue) — a card stranded face-down in hand is unplayable, not just unpolished.

int event_add_flip_card(struct Card *card) {
    if (card == NULL)
        return -1;

    // reduced_motion: reveal without the pinch. The reveal itself is a state
    // change, not motion — only its animation is skipped.
    if (g_settings.reduced_motion) {
        card->facing = false;
        return -1;
    }

    int i = event_get_empty_slot();
    if (i != -1) {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = EVENT_FLIP_CARD;
        g_events[i].duration = FLIP_CARD_FRAMES;
        g_events[i].current_time = 0;
        g_events[i].draw = &card->draw;
        g_events[i].card = card;

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    card->facing = false; // no slot — never leave the card face-down
    return -1;
}

void event_run(void) {
    for(int i = 0; i < MAX_EVENTS; i++)
    {
        if (g_events[i].active)
        {
            DEBUG_PRINTF("Running Event %d\n", g_events[i].type);
            if (g_event_types[g_events[i].type].func != NULL)
            {
                g_event_types[g_events[i].type].func(i);
            }
            if (g_events[i].current_time == g_events[i].duration)
            {
                g_events[i].active = false;
                continue;
            }
            g_events[i].current_time++;
        }
    }

    // #1010: movement tween — the reference spring (moveable.lua:405-457)
    // runs every frame on every moveable, so card positions are driven here,
    // not by the event funcs. Events re-target by writing final_x/final_y at
    // init; this pass steps each card's persistent spring toward them and
    // keeps gliding after the event's slot is freed (the spring outlives the
    // event, exactly like the reference where move logic is independent of
    // the animation queue). Base dt = 1/60 (vblank-locked); #2475 scales it by
    // the sequence clock inside move_springs_tick() so motion and the waits
    // that gate on it share one clock.
    move_springs_tick(1.0f / 60.0f);
}

// Event funcs

float lerp(float start, float end, float t)
{
    if (end == start) return end;
    if (t >= 1.0f) return end;
    return (end - start) * t + start;
}

float lerp4(float a, float b, float t, float exponent)
{
    if (t < 0.0f) return a;
    if (t > 1.0f) return b;
  
    float normalizedT;
    if (exponent > 0.0f) {
      normalizedT = powf(t, exponent);
    } else if (exponent < 0.0f) {
      normalizedT = 1.0f - powf(1.0f - t, -exponent);
    } else {
      normalizedT = t; // Linear interpolation if exponent is 0
    }
  
    return (1.0f - normalizedT) * a + normalizedT * b;
}

// #830: single source of truth for card_location -> container draw-object
// lookup. Each arm returns exactly the same array access the per-event
// switches used to re-implement; unknown locations return NULL.

void event_remove_joker_indexed(int removed_index);

static struct DrawObject *event_location_draw_obj(int loc, int idx);

// #2131: extended from SHAKE and POP (which #2122 converted) to every family
// whose draw lives in the joker rail. The add path now records the index via
// event_bind_joker_draw(), and event_remove_joker_indexed() repairs it at
// removal time, so re-pointing the draw from the (repaired) index each frame
// keeps the animation on the joker it was aimed at.
//
// Returns NULL when the index no longer names a joker in the rail; callers skip
// rather than write.
static struct DrawObject *event_refresh_draw(struct Event *event) {
    if (event->card_location == EVENT_CARD_LOCATION_JOKER) {
        event->draw = event_location_draw_obj(event->card_location, event->card_index);
    }
    return event->draw;
}

// #2122: called by game_remove_joker() once it has shifted the rail. An event
// aimed at the joker that just went has nothing left to animate, so it is
// deactivated; every event aimed at a joker that sorted AFTER the removed one
// moves down a slot with it, because that is where its joker now lives.
//
// Decrementing rather than blanket-cancelling is what keeps a pop aimed at a
// surviving joker running -- a blanket cancel would fix the wrong-entity bug
// by making every pop in a removal frame silently vanish.
void event_remove_joker_indexed(int removed_index) {
    for (int i = 0; i < MAX_EVENTS; i++) {
        if (!g_events[i].active)
            continue;
        if (g_events[i].card_location != EVENT_CARD_LOCATION_JOKER)
            continue;

        if (g_events[i].card_index == removed_index) {
            g_events[i].active = false;
            g_events[i].draw = NULL;
            if (g_event_count > 0)
                g_event_count--;
        } else if (g_events[i].card_index > removed_index) {
            g_events[i].card_index--;
            g_events[i].draw = &g_game_state.jokers.jokers[g_events[i].card_index].draw;
        }
    }
}

// #2876: a value array that shifts its elements in place moves the occupants
// but not the addresses an event holds. Cancel every event aimed at a
// DrawObject inside [base, base + bytes) before the shift, rather than letting
// it animate whichever element lands on that address next.
void event_cancel_draws_in_range(const void *base, size_t bytes) {
    if (base == NULL || bytes == 0)
        return;
    uintptr_t lo = (uintptr_t)base;
    uintptr_t hi = lo + bytes;
    for (int i = 0; i < MAX_EVENTS; i++) {
        if (!g_events[i].active)
            continue;
        uintptr_t addr = (uintptr_t)g_events[i].draw;
        if (g_events[i].draw == NULL || addr < lo || addr >= hi)
            continue;
        g_events[i].active = false;
        g_events[i].draw = NULL;
        g_events[i].card = NULL;
        if (g_event_count > 0)
            g_event_count--;
    }
}

static struct DrawObject *event_location_draw_obj(int loc, int idx)
{
    switch (loc)
    {
        case EVENT_CARD_LOCATION_HAND:
            return &g_game_state.hand.cards[idx]->draw;
        case EVENT_CARD_LOCATION_PLAYED:
            return &g_game_state.played_hand.cards[idx]->draw;
        case EVENT_CARD_LOCATION_JOKER:
            // #2122: jokers[] is a value array that game_remove_joker()
            // shifts left, so an index is only meaningful against the live
            // count. Bound it here rather than at each call site -- this is
            // the third site to reimplement this check differently.
            if (idx < 0 || idx >= g_game_state.jokers.joker_count)
                return NULL;
            return &g_game_state.jokers.jokers[idx].draw;
        case EVENT_CARD_LOCATION_CONSUMABLES:
            return game_consumable_draw(&g_game_state.consumables.items[idx]);
        case EVENT_CARD_LOCATION_BOOSTER_ITEMS:
            return &g_game_state.shop.booster_items[idx].info.card.draw;
        default:
            return NULL;
    }
}

// EVENT_MOVE_CARD

void event_init_move_card(int index)
{
    struct Event *event = &(g_events[index]);

    switch(event->card_location)
    {
        case EVENT_CARD_LOCATION_HAND:
        case EVENT_CARD_LOCATION_PLAYED:
        case EVENT_CARD_LOCATION_JOKER:
        {
            // #2131: honour the NULL. event_location_draw_obj() returns NULL
            // for a joker index outside the live rail (#2122 gave that arm its
            // bound), and this call site dereferenced the result unchecked.
            struct DrawObject *draw = event_location_draw_obj(event->card_location, event->card_index);
            if (draw == NULL)
                break;
            draw->initial_x = draw->x;
            draw->initial_y = draw->y;
            draw->final_x = event->position.x;
            draw->final_y = event->position.y;
            // #2499: this motion now owns the card's target. The hand layout
            // re-targets final_x/final_y every frame (game_update_ingame_hand),
            // which silently undid a discard thrown to SCREEN_WIDTH + 10: the
            // clobber moved out of the draw in #2473 and straight into the
            // update. The layout gives the target back when it next lays the
            // card out (event_init_arrange_cards / game_set_card_hand_final_positions).
            draw->motion_owns_target = true;
            break;
        }
    }
}

// #1010: position integration moved to move_springs_tick() (the reference
// spring runs every frame, not only while the event is queued) — this func
// only keeps the queue slot occupied for `duration` frames so call-site
// sequencing (WAIT stages) is unchanged.
void event_func_move_card(int index)
{
    (void)index;
}

// #1010: the movement-tween spring pass (§5.5, moveable.lua:405-457).
// Stepped once per frame from event_run(); drives every card in the in-game
// locations toward its final_x/final_y. Events re-target by setting finals
// at init; overlapping events can't fight because the spring state lives on
// the DrawObject (reference: vel lives on each moveable). The settle dead
// zone parks the card (kills residual oscillation AND stale velocity left on
// recycled DrawObjects — a re-spawned card with final == pos must not drift).
// reduced_motion → instant park at the target (no motion).

static void move_card_spring(struct DrawObject *draw, float dt, bool snap)
{
    if (draw == NULL)
        return;
    // PSP-174: stagger delay — card holds position until delay expires
    if (draw->spring_delay > 0)
    {
        draw->spring_delay--;
        return;
    }
    if (snap)
    {
        draw->x = draw->final_x;
        draw->y = draw->final_y;
        draw->spring_vx = 0.0f;
        draw->spring_vy = 0.0f;
        return;
    }
    if (move_spring_settled(draw->x, draw->spring_vx, draw->final_x) &&
        move_spring_settled(draw->y, draw->spring_vy, draw->final_y))
    {
        draw->x = draw->final_x;
        draw->y = draw->final_y;
        draw->spring_vx = 0.0f;
        draw->spring_vy = 0.0f;
        return;
    }
    draw->x = move_spring_step(draw->x, &draw->spring_vx, draw->final_x, dt);
    draw->y = move_spring_step(draw->y, &draw->spring_vy, draw->final_y, dt);
}

// #2475/#2499: one clock per sequence — the ONE derivation of a speed factor.
//
// `card_motion_clock_scale()` is GAMESPEED itself (g_settings.speed) clamped to
// the shipped range: the number of 1/60 motion steps a wall frame advances by.
// It is read by `move_springs_tick()` (motion) and, inverted, by the two places
// a sequence seeds its count clock (`events_actions_generic.c`,
// `events_score.c`), so 1/speed is derived in one place instead of two that
// disagreed about the ceiling.
//
// #2499: it reads the SETTINGS speed, not `g_current_speedup`. That global is
// the count clock — `inc_score_count()` decays it 0.8x every six scoring
// increments so the numbers accelerate while the hand counts — and reading it
// here made the cards accelerate with the numbers. Settings may be unset in
// host tests (speed 0), which reads as 1x rather than a division by zero.
float card_motion_clock_scale(void) {
    float speed = g_settings.speed > 0.0f ? g_settings.speed : 1.0f;
    if (speed < SEQUENCE_SPEED_MIN)
        speed = SEQUENCE_SPEED_MIN;
    if (speed > SEQUENCE_SPEED_MAX)
        speed = SEQUENCE_SPEED_MAX;
    return speed;
}

static int move_location_count(int loc) {
    switch (loc) {
    case EVENT_CARD_LOCATION_HAND:
        return g_game_state.hand.card_count;
    case EVENT_CARD_LOCATION_PLAYED:
        return g_game_state.played_hand.card_count;
    case EVENT_CARD_LOCATION_JOKER:
        return g_game_state.jokers.joker_count;
    case EVENT_CARD_LOCATION_CONSUMABLES:
        return g_game_state.consumables.item_count;
    case EVENT_CARD_LOCATION_BOOSTER_ITEMS:
        return g_game_state.shop.booster_item_count;
    default:
        return 0;
    }
}

// #2475: "has the motion this stage started arrived?" — asked of a location
// rather than of a frame count, because the spring's settle time depends on
// the distance travelled and a counted wait cannot know it.
bool move_springs_idle(int card_location) {
    int count = move_location_count(card_location);
    for (int i = 0; i < count; i++) {
        struct DrawObject *draw = event_location_draw_obj(card_location, i);
        if (draw == NULL)
            continue;
        if (draw->spring_delay > 0)
            return false;
        if (!move_spring_settled(draw->x, draw->spring_vx, draw->final_x))
            return false;
        if (!move_spring_settled(draw->y, draw->spring_vy, draw->final_y))
            return false;
    }
    return true;
}

// #2475: a motion event that still owns a card's painted transform. Scale/
// angle channels are composed at draw (#2474), so "the event is over" is the
// only honest test that the motion completed; a channel value is not, because
// pop/juice cross their identity mid-animation.
static bool event_is_motion(const struct Event *event) {
    switch (event->type) {
    case EVENT_POP_UP_CARD:
    case EVENT_FLIP_CARD:
    case EVENT_POP:
    case EVENT_JUICE:
    case EVENT_DISSOLVE:
    case EVENT_SHATTER:
    case EVENT_SHAKE:
    case EVENT_EXPLODE:
        return true;
    default:
        return false;
    }
}

static bool draw_belongs_to_location(const struct DrawObject *draw, int card_location) {
    int count = move_location_count(card_location);
    for (int i = 0; i < count; i++) {
        if (event_location_draw_obj(card_location, i) == draw)
            return true;
    }
    return false;
}

bool card_motion_idle(int card_location) {
    if (!move_springs_idle(card_location))
        return false;

    for (int i = 0; i < MAX_EVENTS; i++) {
        struct Event *event = &g_events[i];
        if (!event->active || !event_is_motion(event))
            continue;
        struct DrawObject *draw = event->draw;
        if (draw == NULL && event->card != NULL)
            draw = &event->card->draw;
        if (draw == NULL)
            continue;
        if (draw->alpha <= 0.0f)
            continue; // already faded out: nothing left to arrive
        if (draw_belongs_to_location(draw, card_location))
            return false;
    }
    return true;
}

static void move_springs_step_all(float dt, bool snap) {
    for (int loc = EVENT_CARD_LOCATION_HAND; loc <= EVENT_CARD_LOCATION_BOOSTER_ITEMS; loc++)
    {
        if (loc == EVENT_CARD_LOCATION_SHOP_SINGLES)
            continue; // shop singles' finals are always snapped to rest
        int count = move_location_count(loc);
        for (int i = 0; i < count; i++)
            move_card_spring(event_location_draw_obj(loc, i), dt, snap);
    }
}

void move_springs_tick(float dt) {
    bool snap = g_settings.reduced_motion;

    // #2475: motion runs on the sequence clock (see card_motion_clock_scale).
    // Sub-step so a 4x frame is four 1/60 integrations rather than one 0.066s
    // jump, which move_spring_step() would clamp to 0.05 and under-run.
    float remaining = dt * card_motion_clock_scale();
    if (!(remaining > 0.0f))
        return;
    do {
        float step = remaining > (1.0f / 60.0f) ? (1.0f / 60.0f) : remaining;
        move_springs_step_all(step, snap);
        remaining -= step;
    } while (remaining > 1e-4f);
}

// EVENT_ARRANGE_CARDS

void event_init_arrange_cards(int index)
{
    struct Event *event = &(g_events[index]);

    switch(event->card_location)
    {
        case EVENT_CARD_LOCATION_HAND:
        {
            game_set_card_hand_initial_positions();
            game_set_card_hand_final_positions();
            // #1769: the PSP-174 centre-out stagger is gone. It set
            // spring_delay = dist*2, so the middle card moved first and the
            // outer cards lagged — the visible "squeeze" ripple, and the one
            // the score coroutine triggers on its very first act
            // (events_score.c:140), so it fired on every played hand. The
            // comment claimed it prevented squish; what it prevented was the
            // cards arriving together, which is the motion the reference
            // actually has. Even spacing comes from the final positions, not
            // from a delay.
            for (int i = 0; i < g_game_state.hand.card_count; i++)
                g_game_state.hand.cards[i]->draw.spring_delay = 0;
            break;
        }
        case EVENT_CARD_LOCATION_PLAYED:
        {
            if (event->sub_type == 1)
                game_set_card_scored_row_positions();
            else
                game_set_card_played_hand_final_position();
            break;
        }
        case EVENT_CARD_LOCATION_JOKER:
        {
            game_set_initial_final_joker_position();
            break;
        }
        case EVENT_CARD_LOCATION_CONSUMABLES:
        {
            game_set_initial_final_consumable_position();
            break;
        }
        case EVENT_CARD_LOCATION_BOOSTER_ITEMS:
        {
            break;
        }
        case EVENT_CARD_LOCATION_SHOP_SINGLES:
        {
            // #841: voucher purchase — the voucher is consumed instantly at the
            // call site (voucher_available = false) and shop slots are already
            // final (game_set_shop_card_positions snaps initial=final), so the
            // animation lives in event_func_arrange_cards: the singles row pops.
            break;
        }
    }

    // #2499: this event IS the layout re-applying, so it takes the target back
    // from any motion that aimed the card (EVENT_MOVE_CARD). One place for every
    // location: the layout functions above have just written final_x/final_y,
    // and the per-frame hand pass must start doing so again.
    for (int i = 0; i < move_location_count(event->card_location); i++) {
        struct DrawObject *draw = event_location_draw_obj(event->card_location, i);
        if (draw != NULL)
            draw->motion_owns_target = false;
    }
}

// #1010: position integration for all locations except SHOP_SINGLES moved to
// move_springs_tick() (the reference spring runs every frame) — the arrange
// event only re-targets via final_x/final_y at init. The SHOP_SINGLES arm is
// kept: it animates SCALE (the voucher purchase pop), which the spring pass
// does not touch.

void event_func_arrange_cards(int index)
{
    struct Event *event = &(g_events[index]);

    switch(event->card_location)
    {
        case EVENT_CARD_LOCATION_SHOP_SINGLES:
        {
            // #841: voucher purchase — damped scale pop across the row (the
            // shop reacts as the voucher is consumed). No-op under
            // reduced_motion; completes at scale 1.0 (sinf(10π)=0).
            if (g_settings.reduced_motion)
                break;
            float t = event->duration == 0 ? 0.0f : ((float)event->current_time / (float)event->duration);
            for(int i = 0; i < g_game_state.shop.total_items; i++)
            {
                if (!g_game_state.shop.items[i].available)
                    continue;
                struct DrawObject *draw = (struct DrawObject *)&g_game_state.shop.items[i].info;
                // #2474: a motion multiplier, not the base scale — the base is
                // layout's and this row's draw owns its own composition.
                draw->pop_scale = 1.0f + 0.35f * powf(2.0f, -10.0f * t) * sinf(10.0f * M_PI * t);
            }
            break;
        }
        default:
            break;
    }
}

// EVENT_SCORE_NUMBER

static double g_current_quad_angle = 0.0;
static int g_floater_stack = 0;

// #1549: the chip popup's own cue. Moveable:juice_up() defaults to amount 0.4,
// rot_amt a random ±0.6·amount (moveable.lua:250-267) — the Card wrapper's ×0.4
// (card.lua:4335) does not apply, because the reference juices a UIElement here.
// The volume is the port's, not the reference's: `play_sound('chips2')` passes
// no volume (LOVE's default 1.0) while every scoring cue in this port sits at
// 0.4 (chips1/multhit1, src/automated_events.c), so chips2 joins that row.
#define CHIP_POPUP_JUICE_AMOUNT 0.4f
#define CHIP_POPUP_JUICE_ROT_FRAC 0.6f
#define CHIP_POPUP_SFX_VOLUME 0.4f

void score_floater_stack_reset(void) { g_floater_stack = 0; }

void event_init_show_number(int index)
{
    struct Event *event = &(g_events[index]);

    struct Card *card = NULL;
    struct Joker *joker = NULL;

    switch(event->card_location)
    {
    // #1390: card_index == -1 is the established "no card" sentinel (the
    // cashout money floaters in events_actions.c pass it deliberately) and
    // the sibling accessor aux_automated_event_get_card_draw() guards it
    // the same way. Indexing with it reads before the array — within the
    // same struct, so only UBSan sees it.
    case EVENT_CARD_LOCATION_HAND: {
        if (event->card_index >= 0)
            card = g_game_state.hand.cards[event->card_index];
        break;
    }
        case EVENT_CARD_LOCATION_PLAYED:
        {
            if (event->card_index >= 0)
                card = g_game_state.played_hand.cards[event->card_index];
            break;
        }
        case EVENT_CARD_LOCATION_JOKER:
        {
            // #2131: bound against the live count, not just >= 0. A floater
            // queued at a joker index and outlived by a removal would otherwise
            // name a slot past the rail here, leaving score_number.joker
            // pointing at a joker nobody owns. Mirrors the -1 guard above and
            // the bound event_location_draw_obj() puts on the same arm.
            if (event->card_index >= 0 && event->card_index < g_game_state.jokers.joker_count)
                joker = &g_game_state.jokers.jokers[event->card_index];
            break;
        }
    }

    g_game_state.score_number.show_score_number = true;
    g_game_state.score_number.score_number_type = event->sub_type;
    g_game_state.score_number.card = card;
    g_game_state.score_number.joker = joker;
    switch(event->sub_type)
    {
        case SCORE_NUMBER_ADD_CHIPS:
            snprintf(event->text, sizeof(event->text), "+%g", event->number);
            break;
        case SCORE_NUMBER_ADD_MULT:
            snprintf(event->text, sizeof(event->text), "+%g MULT", event->number);
            break;
        case SCORE_NUMBER_MULT_MULT:
            snprintf(event->text, sizeof(event->text), "x%g MULT", event->number);
            break;
        case SCORE_NUMBER_ADD_MONEY:
            snprintf(event->text, sizeof(event->text), "$%g", event->number);
            break;
        case SCORE_NUMBER_AGAIN:
            snprintf(event->text, sizeof(event->text), "%s", "AGAIN");
            break;
    }
    // Keep g_game_state.score_number.text in sync for legacy code paths
    snprintf(g_game_state.score_number.text, sizeof g_game_state.score_number.text, "%s", event->text);
    g_game_state.score_number.back_quad_scale = 0.0;    
    g_current_quad_angle += 0.1;
    g_game_state.score_number.back_quad_angle = g_current_quad_angle;

    // #1549: arm the chip popup's cue. The kick starts on the popup's first
    // *visible* frame (event_func_show_number, below) — the same instant the
    // reference juices the counter and plays the sound — not on the frame the
    // floater was queued for the stacking delay.
    if (event->sub_type == SCORE_NUMBER_ADD_CHIPS) {
        g_game_state.score_number.juice_scale_amt = CHIP_POPUP_JUICE_AMOUNT;
        // moveable.lua:257: rot_amt = rot_amt or pseudorandom_element({±0.6·amount}).
        // Cosmetic stream (#853) — the sign is juice, never gameplay randomness.
        float rot_amt = CHIP_POPUP_JUICE_AMOUNT * CHIP_POPUP_JUICE_ROT_FRAC;
        g_game_state.score_number.juice_rot_amt = game_util_cosmetic_rand(0, 1) ? -rot_amt : rot_amt;
        g_game_state.score_number.juice_start_frame = -1; // armed, not started
    }

    // Sequence: each floater delays 300ms (18 frames) more
    event->start_delay = g_floater_stack * 18;

    // Assign vertical stacking offset and horizontal displacement per card
    event->position.y = (float)(g_floater_stack * 14);
    // Slight X displacement so consecutive floaters don't stack at the same position
    event->position.x = (float)(g_floater_stack * 6);
    g_floater_stack++;
}

void event_func_show_number(int index)
{
    struct Event *event = &(g_events[index]);

    // Delay: hold before first appearance to sequence floaters (#441)
    if (event->start_delay > 0) {
        event->start_delay--;
        return;
    }

    if (event->duration == event->current_time)
    {
        // Check if any other show_number events are still active before hiding
        bool other_active = false;
        for (int _ei = 0; _ei < MAX_EVENTS; _ei++) {
            if (_ei != index && g_events[_ei].active && g_events[_ei].type == EVENT_SHOW_NUMBER) {
                other_active = true;
                break;
            }
        }
        if (!other_active)
            g_game_state.score_number.show_score_number = false;
    }
    else
    {
        g_game_state.score_number.show_score_number = true;
    }

    // #996: float bob (text.lua DynaText float, 2.666 rad/s) — the score
    // floater rides a ±3 px sine, added on top of the vertical stack offset.
    // t_sec counts from the first visible frame (start_delay consumed above).
    float float_bob = 0.0f;
    if (!g_settings.reduced_motion)  // text.lua convention: zeroed when reduced
        float_bob = sinf(2.666f * ((float)(event->current_time - event->start_delay) / 60.0f)) * 3.0f;
    g_game_state.score_number.y_offset = event->position.y + float_bob;
    g_game_state.score_number.x_offset = event->position.x;

    if (g_settings.reduced_motion)
    {
        // pop_in completes instantly (text.lua:194); backdrop static.
        g_game_state.score_number.text_scale = 1.5;
        g_game_state.score_number.back_quad_scale = 2.0;
        g_game_state.score_number.back_quad_angle = g_current_quad_angle;
    }
    else
    {
        g_game_state.score_number.text_scale = lerp4(0.0, 1.5, event->duration == 0 ? 0.0f : ((float)event->current_time / ((float)event->duration / 4.0f)), -2.0f); 
        g_game_state.score_number.back_quad_scale = lerp4(0.0, 2.0, event->duration == 0 ? 0.0f : ((float)event->current_time / ((float)event->duration / 2.0f)), -2.0f); 
        g_game_state.score_number.back_quad_angle = lerp4(g_current_quad_angle, g_current_quad_angle + 0.2, event->duration == 0 ? 0.0f : ((float)event->current_time / ((float)event->duration / 2.0f)), -2.0f);
    }

    // #1549: the chip popup's cue, on its first visible frame (the start_delay
    // gate above has just drained) — chip_UI:juice_up() + play_sound('chips2'),
    // common_events.lua:58-62. Sound is not motion, so it plays under reduced
    // motion too; the reference gates only the kick (moveable.lua:251).
    if (event->sub_type == SCORE_NUMBER_ADD_CHIPS) {
        if (g_game_state.score_number.juice_start_frame < 0) {
            g_game_state.score_number.juice_start_frame = event->current_time;
            audio_play_sfx(SFX_CHIPS2, CHIP_POPUP_SFX_VOLUME);
        }
        if (!g_settings.reduced_motion) {
            // The kick runs on its own clock, in REAL seconds in the reference
            // (moveable.lua:272); the event system is frame based at 60 fps, the
            // same conversion event_func_juice uses (#914).
            float t_sec = (float)(event->current_time - g_game_state.score_number.juice_start_frame) / 60.0f;
            float scale_mod = juice_scale_mod(g_game_state.score_number.juice_scale_amt, t_sec);
            // Rotation enters at 2× (moveable.lua:448: des_r = T.r + juice.r*2);
            // of the two things this popup draws, only the backdrop quad carries
            // an angle, so the text rides the scale kick alone.
            float rot_mod = juice_rot_mod(g_game_state.score_number.juice_rot_amt, t_sec) * 2.0f;
            // Multiplicative, like every other juice in the port — event_func_juice
            // writes a multiplier into draw->juice_scale, and the draw paths apply it.
            g_game_state.score_number.text_scale *= (double)(1.0f + scale_mod);
            g_game_state.score_number.back_quad_scale *= (double)(1.0f + scale_mod);
            g_game_state.score_number.back_quad_angle += (double)rot_mod;
        }
    }
}

// EVENT_SHAKE

void event_init_shake(int index)
{
    struct Event *event = &(g_events[index]);

    if (event_refresh_draw(event) == NULL)
        return; // #2122

    // #2474: the wobble is an addend, so the card's base angle survives it.
    event->draw->shake_angle = 0.0f;
}

void event_func_shake(int index)
{
    struct Event *event = &(g_events[index]);

    // #2122: re-resolve before every write -- the rail may have shifted under
    // this event since the last frame.
    if (event_refresh_draw(event) == NULL)
        return;

    float shake_amount = 0.5f * sinf(10.0f * (float)event->current_time);

    // #1071: zero-guard the ratio like every other event func — a 0-duration
    // shake would otherwise divide 0/0 → NaN → draw->angle poisoned.
    float dampening_factor = 1.0f - (event->duration == 0 ? 1.0f : ((float)event->current_time / (float)event->duration));
    if (dampening_factor < 0.0f) {
        dampening_factor = 0.0f;
    }

    event->draw->shake_angle += shake_amount;
    event->draw->shake_angle *= dampening_factor;
}

// EVENT_POP — #2474: the damped-sine overshoot is a MULTIPLIER on the base
// scale (draw->pop_scale), composed at draw, so a card that is also flipped or
// dissolving keeps both motions instead of the last writer winning.

void event_init_pop(int index)
{
    struct Event *event = &(g_events[index]);

    if (event_refresh_draw(event) == NULL)
        return; // #2122

    event->draw->pop_scale = 1.0f;
}

void event_func_pop(int index)
{
    struct Event *event = &(g_events[index]);

    if (event_refresh_draw(event) == NULL)
        return; // #2122

    float frequency = 10.0f;
    float damping_ratio = 1.0f;

    // #1071: zero-guard — a 0-duration pop would divide 0/0 → NaN scale.
    float progress = event->duration == 0 ? 1.0f : ((float)event->current_time / (float)event->duration);

    event->draw->pop_scale =
        1.0f + 0.5f * powf(2.0f, -10.0f * progress * damping_ratio) * sinf(frequency * M_PI * progress);
}

// EVENT_POP_UP_CARD — #841: flip on use (§3, card.lua use flow). The card
// turns edge-on and back: scale dips 1→0.15→1 (|cos(πt)|, floored so the
// draw paths' `if (scale <= 0) scale = 1` clamp never fires mid-flip) while
// angle sweeps 0→2π, so it completes at identity with no visual snap.
//
// #2474: the pinch is draw->flip_scale and the sweep draw->flip_angle — a
// multiplier/addend composed at draw. Before this the event wrote
// draw->scale/draw->angle absolutely and zeroed them again, which erased the
// scored row's fan angle as each card popped.

void event_init_pop_up_card(int index)
{
    struct Event *event = &(g_events[index]);

    if (event_refresh_draw(event) == NULL)
        return; // #2131

    event->draw->flip_scale = 1.0f;
    event->draw->flip_angle = 0.0f;
}

void event_func_pop_up_card(int index)
{
    struct Event *event = &(g_events[index]);
    struct DrawObject *draw = event_refresh_draw(event);
    if (draw == NULL) return;

    float t = event->duration == 0 ? 1.0f : ((float)event->current_time / (float)event->duration);
    if (t > 1.0f) t = 1.0f;

    draw->flip_scale = 0.15f + 0.85f * fabsf(cosf(M_PI * t));
    draw->flip_angle = 2.0f * M_PI * t;

    if (event->current_time == event->duration)
    {
        // Completion: identity — the card is about to be dissolved.
        draw->flip_scale = 1.0f;
        draw->flip_angle = 0.0f;
    }
}

// EVENT_FLIP_CARD — #1596: flip-on-reveal. Same squeeze-and-sweep as the
// use-flip above, plus the face swap the use-flip has no use for: the card
// arrives face-down, the pinch runs 1→0.15→1 over 18 frames (0.3 s), and the
// face turns up where the card is thinnest — the reference swaps its sprite
// face at width 0 (card.lua:4122-4134), so no frame shows a full-size face
// change. Every terminal path leaves the card face-up at identity.
//
// #2474: the motion lives in draw->flip_scale/flip_angle; the base transform
// (the hand layout's position/angle/scale) is never touched, so the flip
// composes with whatever the layout owns.

void event_init_flip_card(int index) {
    struct Event *event = &(g_events[index]);

    if (event->draw == NULL)
        return;
    event->draw->flip_scale = 1.0f;
    event->draw->flip_angle = 0.0f;
}

void event_func_flip_card(int index) {
    struct Event *event = &(g_events[index]);
    struct DrawObject *draw = event->draw;
    if (draw == NULL)
        return;

    float t = event->duration == 0 ? 1.0f : ((float)event->current_time / (float)event->duration);
    if (t > 1.0f)
        t = 1.0f;

    if (t >= 0.5f && event->card != NULL)
        event->card->facing = false;

    draw->flip_scale = 0.15f + 0.85f * fabsf(cosf(M_PI * t));
    draw->flip_angle = 2.0f * M_PI * t;

    if (event->current_time == event->duration) {
        draw->flip_scale = 1.0f;
        draw->flip_angle = 0.0f;
        if (event->card != NULL)
            event->card->facing = false;
    }
}

// EVENT_INTERPOLATE_VALUE

void event_init_interpolate_value(int index)
{
    struct Event *event = &(g_events[index]);

    *(event->value_pointer) = event->start_value;
}

void event_func_interpolate_value(int index)
{
    struct Event *event = &(g_events[index]);

    *(event->value_pointer) = lerp(event->start_value, event->end_value, event->duration == 0 ? 0.0f : ((float)event->current_time / (float)event->duration));
}

// EVENT_JUICE — #914: the universal pulse (§5.1, moveable.lua:250-276).
// 0.4 s fixed duration (JUICE_DURATION_FRAMES, events_api.h); the kick writes
// draw->juice_scale (multiplier) and draw->juice_angle (addend), which the
// draw paths compose with draw_spring and idle motion. Reference time base is
// REAL seconds; the event system is frame based at 60 fps, so
// t_sec = current_time / 60.0.

int event_add_juice(struct DrawObject *draw, float amount, float rot_amount)
{
    if (draw == NULL) return -1;
    // Reference gates the kick entirely under reduced_motion (moveable.lua:251).
    if (g_settings.reduced_motion) return -1;

    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = EVENT_JUICE;
        g_events[i].duration = JUICE_DURATION_FRAMES;
        g_events[i].current_time = 0;
        g_events[i].draw = draw;
        event_bind_joker_draw(&g_events[i], draw);

        // Card:juice_up wrapper (card.lua:4335-4340): scale_amt = amount·0.4
        // (default 0.11); rot_amt = ±0.4·rot_amount with random sign (default
        // ±0.16 random when no rotation given).
        float scale_amt = amount > 0.0f ? amount * 0.4f : 0.11f;
        float rot_amt = rot_amount > 0.0f ? 0.4f * rot_amount : 0.16f;
        // #1071: the sign choice is pure juice visual — cosmetic stream, never
        // the gameplay RNG (the #853 split missed this one).
        if (game_util_cosmetic_rand(0, 1))
            rot_amt = -rot_amt;
        g_events[i].juice_scale_amt = scale_amt;
        g_events[i].juice_rot_amt = rot_amt;

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

void event_init_juice(int index)
{
    struct Event *event = &(g_events[index]);

    if (event_refresh_draw(event) == NULL)
        return; // #2131

    // Pre-dip (moveable.lua:264): VT.scale = 1 − 0.6·scale_amt — the card
    // squashes a beat before the kick. Stored as a multiplier so it composes
    // with draw_spring/idle motion instead of clobbering draw->scale.
    event->draw->juice_scale = juice_pre_dip(event->juice_scale_amt);
    event->draw->juice_angle = 0.0f;
}

void event_func_juice(int index)
{
    struct Event *event = &(g_events[index]);
    struct DrawObject *draw = event_refresh_draw(event);
    if (draw == NULL) return;

    // Frame 0 keeps the pre-dip — it must be visible for exactly one drawn
    // frame (the reference's hard VT.scale set at kick start), so skip the
    // write on the first func call.
    if (event->current_time == 0)
        return;

    float t_sec = (float)event->current_time / 60.0f;
    if (t_sec >= JUICE_DURATION_SECS)
    {
        // Exact identity on completion — the (1−τ) decay already hits 0 at
        // τ=1, this guards against any float drift. Base is never touched, so
        // nothing to "restore" beyond the multiplier.
        draw->juice_scale = 1.0f;
        draw->juice_angle = 0.0f;
        return;
    }

    draw->juice_scale = 1.0f + juice_scale_mod(event->juice_scale_amt, t_sec);
    // Rotation enters at 2× (moveable.lua:452: des_r = T.r + ... + juice.r*2).
    draw->juice_angle = 2.0f * juice_rot_mod(event->juice_rot_amt, t_sec);
}

// EVENT_DISSOLVE — #918: dissolve burn / materialize burn-in (§5.2,
// card.lua:2132-2215). PSP has no shader mask, so the approximation animates
// draw->burn_scale (1.0→0.6 out / 0.6→1.0 in, linear; #2474 moved the shrink
// off the base scale) and draw->alpha (fade over the last 0.3 s of the
// dissolve-out / first 0.3 s of the materialize-in). draw->dissolve tracks 0..1
// progress for a future burn overlay. Linear ease (reference: Event ease func =
// t). The caller owns removal after a dissolve-out; materialize-in restores
// neutral state on completion.

static float s_last_materialize_sfx = -1.0f; // G.last_materialized (#1485)

int event_add_dissolve(struct DrawObject *draw, int materialize)
{
    return event_add_dissolve_dur(draw, materialize,
        materialize ? MATERIALIZE_FRAMES : DISSOLVE_FRAMES);
}

// #997: duration-parameterized variant — booster contents use 1.5·GS (0.9 s,
// card.lua:1797) instead of the 0.6 s default. All other semantics match
// event_add_dissolve (scale/alpha burn, reduced_motion gate).
int event_add_dissolve_dur(struct DrawObject *draw, int materialize, int frames)
{
    if (draw == NULL) return -1;

    // #1485: materialize-in sound — play_sound('whoosh1', rand*0.1+0.6, 0.3)
    // (card.lua:2213), gated by `G.last_materialized + 0.01 < REAL` so a batch
    // of cards arriving on one frame is one whoosh (card.lua:2210). The
    // reference plays it *before* the reduced_motion gate — that gate governs
    // the motion, not the sound (`silent` has no caller in the port).
    // The reference draws that `math.random()` from its single RNG stream; the
    // port keeps cosmetic draws off the gameplay stream (#853), so the pitch
    // jitter comes from cosmetic_random_float. Visual-only divergence by design.
    if (materialize && g_real_time_sec > s_last_materialize_sfx + 0.01f) {
        s_last_materialize_sfx = g_real_time_sec;
        audio_play_sfx_pitched(SFX_WHOOSH, 0.3f, cosmetic_random_float(0.6f, 0.7f));
        // #2281: the reference plays whoosh AND crumple here (card.lua:2215-2216:
        // pitch rand*0.2+1.2, vol 0.8) — the whoosh-only half above is why the
        // audit read this row as unwired. Same dedup gate covers both.
        audio_play_sfx_pitched(SFX_CRUMPLE, 0.8f, cosmetic_random_float(1.2f, 1.4f));
    }

    // Reference gates under reduced_motion (card.lua:2132 flow follows
    // G.SETTINGS.reduced_motion — matches the juice gate, moveable.lua:251).
    if (g_settings.reduced_motion) return -1;

    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = EVENT_DISSOLVE;
        g_events[i].sub_type = materialize ? 1 : 0;
        g_events[i].duration = frames;
        g_events[i].current_time = 0;
        g_events[i].draw = draw;
        event_bind_joker_draw(&g_events[i], draw);

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

void event_init_dissolve(int index)
{
    struct Event *event = &(g_events[index]);
    struct DrawObject *draw = event_refresh_draw(event);
    if (draw == NULL) return;

    if (event->sub_type == 0)
    {
        // dissolve-out: full card, burns to nothing
        draw->dissolve = 0.0f;
        draw->burn_scale = 1.0f;
        draw->alpha = 1.0f;
    }
    else
    {
        // materialize-in: starts burned, fades/scales in
        draw->dissolve = 1.0f;
        draw->burn_scale = 0.6f;
        draw->alpha = 0.0f;
    }
}

void event_func_dissolve(int index)
{
    struct Event *event = &(g_events[index]);
    struct DrawObject *draw = event_refresh_draw(event);
    if (draw == NULL) return;

    float t = event->duration == 0 ? 1.0f : ((float)event->current_time / (float)event->duration);
    if (t > 1.0f) t = 1.0f;

    if (event->sub_type == 0)
    {
        // dissolve-out (0→1 over 42 frames): shrink 1.0→0.6, alpha fades over
        // the last 0.3 s of the burn (frames 24..42 of 42).
        draw->dissolve = t;
        draw->burn_scale = lerp(1.0f, 0.6f, t);
        float fade_t = (t - 24.0f / DISSOLVE_FRAMES) / (1.0f - 24.0f / DISSOLVE_FRAMES);
        draw->alpha = fade_t <= 0.0f ? 1.0f : (fade_t >= 1.0f ? 0.0f : 1.0f - fade_t);
    }
    else
    {
        // materialize-in (1→0 over 36 frames): grow 0.6→1.0, alpha fades in
        // over the first 0.3 s (frames 0..18 of 36).
        draw->dissolve = 1.0f - t;
        draw->burn_scale = lerp(0.6f, 1.0f, t);
        float fade_t = t / (18.0f / MATERIALIZE_FRAMES);
        draw->alpha = fade_t >= 1.0f ? 1.0f : fade_t;
    }

    if (event->current_time == event->duration)
    {
        // Completion: materialize restores neutral; dissolve-out ends faded
        // (alpha 0) — the caller removes the item right after.
        if (event->sub_type != 0)
        {
            draw->burn_scale = 1.0f;
            draw->alpha = 1.0f;
            draw->dissolve = 0.0f;
        }
    }
}

// EVENT_EXPLODE — #921: the booster rip-open (§3 row 10 / §5.3, card.lua:
// 1975-2069). Base 1.3 s (78 frames @ 60 fps) at 1×, stretched by
// sqrt(game speed) per the reference explode_time formula (#1791).
// Unlike EVENT_JUICE
// this drives the wiggle values every frame itself (juice.handled_elsewhere
// in the reference — the wiggle is continuous, not a one-shot kick). Writes:
//   juice_angle = rot_amp·(sin(5t)+cos(0.33+41.15t)+cos(67.12t))·percent
//   juice_scale = 1 + scale_amp·percent                (grows 0 → scale_amp)
//   alpha       = 1 → 0 over the last 10 %             (dissolve →1 at 1.0×)
// plus a one-shot particle burst + screen shake + SFX at ~0.9× (sub_type is
// the fired flag). The draw paths already compose juice_scale/juice_angle and
// alpha (shop.c _DRAW), so no draw-path change is needed.

int event_add_explode(struct DrawObject *draw, float rot_amp, float scale_amp)
{
    if (draw == NULL) return -1;
    // Reference gates under reduced_motion (same as the juice gate).
    if (g_settings.reduced_motion) return -1;

    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = EVENT_EXPLODE;
        g_events[i].sub_type = 0; // burst not yet fired
        // Reference: explode_time = 1.3 · fac · sqrt(GAMESPEED)
        // (card.lua:1976) — duration stretches with game speed, so the
        // burn tracks the reference at 0.5×/2×/4×, not just 1× (#1791).
        // Unset speed (tests zero settings) falls back to 1× = 78 frames.
        float speed = g_settings.speed > 0.0f ? g_settings.speed : 1.0f;
        g_events[i].duration = (int)(EXPLODE_FRAMES * sqrtf(speed));
        g_events[i].current_time = 0;
        g_events[i].draw = draw;
        event_bind_joker_draw(&g_events[i], draw);
        g_events[i].juice_rot_amt = rot_amp;
        g_events[i].juice_scale_amt = scale_amp;

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

void event_init_explode(int index)
{
    struct Event *event = &(g_events[index]);
    struct DrawObject *draw = event_refresh_draw(event);
    if (draw == NULL) return;

    draw->juice_scale = 1.0f;
    draw->juice_angle = 0.0f;
    draw->alpha = 1.0f;
    draw->dissolve = 0.0f;
}

void event_func_explode(int index)
{
    struct Event *event = &(g_events[index]);
    struct DrawObject *draw = event_refresh_draw(event);
    if (draw == NULL) return;

    float t_sec = (float)event->current_time / 60.0f;
    float percent = event->duration == 0 ? 1.0f : ((float)event->current_time / (float)event->duration);
    if (percent > 1.0f) percent = 1.0f;

    // §5.3: three-oscillator wiggle ramping with explode progress; scale
    // grows 0 → scale_amp over the burn.
    draw->juice_angle = explode_rot_mod(event->juice_rot_amt, t_sec, percent);
    draw->juice_scale = 1.0f + explode_scale_mod(event->juice_scale_amt, percent);

    // Dissolve burn (§3 row 10): dissolve →0.3 at 0.9×, →1 at 1.0×. PSP has
    // no shader mask, so the alpha fade carries the burn-out (dissolve field
    // tracked for a future overlay, same as EVENT_DISSOLVE).
    draw->dissolve = percent;
    float fade_t = (percent - 0.9f) / 0.1f;
    draw->alpha = fade_t <= 0.0f ? 1.0f : (fade_t >= 1.0f ? 0.0f : 1.0f - fade_t);

    // §3 row 10: burst + explosion_release1 + VIBRATION at 0.9× (card.lua:2051).
    if (!event->sub_type && percent >= 0.9f)
    {
        event->sub_type = 1;
        static const uint32_t s_explode_palette[] = {COLOR_RGBA_BLACK, COLOR_PLAY_ORANGE, COLOR_BLIND_RED,
                                                     COLOR_GOLD, COLOR_JOKER_RARITY_COMMON}; // card.lua:2136
        particles_spawn_chip_palette_burst_ex(draw->x + BOOSTER_WIDTH / 2.0f,
                                              draw->y + BOOSTER_HEIGHT / 2.0f,
                                              EXPLODE_BURST_PARTICLE_COUNT, s_explode_palette, 5,
                                              EXPLODE_BURST_SPEED * 0.5f, EXPLODE_BURST_SPEED,
                                              EXPLODE_BURST_SCALE, 1.0f / (EXPLODE_BURST_LIFE_SECS * 60.0f));
        screen_shake_add_vibration(1.0f); // VIBRATION += 1 (card.lua:2051)
        audio_play_sfx(SFX_EXPLOSION, 0.5f);
    }

    if (event->current_time == event->duration)
    {
        // Burned out — the caller hides/removes. Restore identity so no stale
        // multiplier leaks onto a recycled DrawObject.
        draw->juice_scale = 1.0f;
        draw->juice_angle = 0.0f;
        draw->alpha = 0.0f;
    }
}

// EVENT_SHATTER — #998: glass-card shatter (§3 row 11, card.lua:2081-2130).
// 42 frames (0.7 s). dissolve 0→1 over the first 0.5× (0.35 s) with alpha and
// scale burning in step (no shader mask, same convention as EVENT_DISSOLVE), a
// one-shot pale-white shard burst at ~0.1×, then the caller removes the card at
// ~0.55×. Writes:
//   dissolve = min(percent / 0.5, 1)   (reaches 1 at 0.5×)
//   alpha    = 1 − dissolve            (fully gone at 0.5×)
//   burn_scale = lerp(1.0, 0.6, dissolve)   (#2474: a multiplier, not the base)
// plus the one-shot pale-white shard burst (sub_type is the fired flag).

int event_add_shatter(struct DrawObject *draw)
{
    if (draw == NULL) return -1;
    // Reference gates under reduced_motion (same as the juice/dissolve gate).
    if (g_settings.reduced_motion) return -1;

    int i = event_get_empty_slot();
    if (i != -1)
    {
        g_event_count++;

        g_events[i].active = true;
        g_events[i].type = EVENT_SHATTER;
        g_events[i].sub_type = 0; // shard burst not yet fired
        g_events[i].duration = SHATTER_FRAMES;
        g_events[i].current_time = 0;
        g_events[i].draw = draw;
        event_bind_joker_draw(&g_events[i], draw);

        g_event_types[g_events[i].type].init(i);
        return i;
    }

    return -1;
}

void event_init_shatter(int index)
{
    struct Event *event = &(g_events[index]);
    struct DrawObject *draw = event_refresh_draw(event);
    if (draw == NULL) return;

    draw->dissolve = 0.0f;
    draw->burn_scale = 1.0f;
    draw->alpha = 1.0f;
}

void event_func_shatter(int index)
{
    struct Event *event = &(g_events[index]);
    struct DrawObject *draw = event_refresh_draw(event);
    if (draw == NULL) return;

    float percent = event->duration == 0 ? 1.0f : ((float)event->current_time / (float)event->duration);
    if (percent > 1.0f) percent = 1.0f;

    // §3 row 11: dissolve 0 → 1 at 0.5× (0.35 s). Alpha/scale carry the burn
    // since PSP has no shader mask (dissolve field tracked for a future overlay).
    float burn = percent / 0.5f;
    if (burn > 1.0f) burn = 1.0f;
    draw->dissolve = burn;
    draw->alpha = 1.0f - burn;
    draw->burn_scale = lerp(1.0f, 0.6f, burn);

    // §3 row 11: pale-white shard burst while the glass burns (card.lua:2101:
    // timer 0.007× / scale 0.3 / speed 4 / life 0.5×).
    if (!event->sub_type && percent >= 0.1f)
    {
        event->sub_type = 1;
        static const uint32_t s_shatter_palette[] = {COLOR_WHITE, COLOR_GREY_LIGHT2, COLOR_RGBA_LIGHT_GREY};
        particles_spawn_chip_palette_burst_ex(draw->x + CARD_WIDTH / 2.0f, draw->y + CARD_HEIGHT / 2.0f,
                                              SHATTER_BURST_PARTICLE_COUNT, s_shatter_palette, 3,
                                              SHATTER_BURST_SPEED_MIN, SHATTER_BURST_SPEED_MAX, SHATTER_BURST_SCALE,
                                              1.0f / (SHATTER_BURST_LIFE_SECS * 60.0f));
    }
}
