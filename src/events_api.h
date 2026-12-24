#pragma once

// ============================================================================
//  Automated Events
// ============================================================================

#define AUTOMATED_EVENT_NONE                0
#define AUTOMATED_EVENT_SCORE               1
#define AUTOMATED_EVENT_DISCARD             2
#define AUTOMATED_EVENT_HAND_CARD_SWAP      3
#define AUTOMATED_EVENT_DRAW                4
#define AUTOMATED_EVENT_CASH_OUT            5
#define AUTOMATED_EVENT_SORT_HAND           6
#define AUTOMATED_EVENT_BUY_JOKER           7
#define AUTOMATED_EVENT_SELL_JOKER          8
#define AUTOMATED_EVENT_BUY_CONSUMABLE      9
#define AUTOMATED_EVENT_SELL_CONSUMABLE     10
#define AUTOMATED_EVENT_USE_PLANET          11
#define AUTOMATED_EVENT_USE_TAROT           12
#define AUTOMATED_EVENT_ADD_SCORE           13
#define AUTOMATED_EVENT_WAIT                14
#define AUTOMATED_EVENT_SELECT_BLIND        15
#define AUTOMATED_EVENT_CEREMONIAL_DAGGER   16
#define AUTOMATED_EVENT_OPEN_BOOSTER        17
#define AUTOMATED_EVENT_ADD_BOOSTER_CARD    18
#define AUTOMATED_EVENT_USE_SPECTRAL         19
#define AUTOMATED_EVENT_GOTO_CASH_OUT       20
#define AUTOMATED_EVENT_GOTO_LOST_END       21
#define AUTOMATED_EVENT_GOTO_WON_END        22
#define AUTOMATED_EVENT_SKIP_BLIND          23
#define AUTOMATED_EVENT_BUY_VOUCHER         24

#define AUTOMATED_EVENT_COUNT               25

void automated_event_set(int event_id, int num_params, ...);
void automated_event_push(int event_id, int num_params, ...);
void automated_event_pop();
bool automated_event_run();

// #977: is the given automated event currently on the stack (0..stack_pos)?
// Used by draw paths to keep a consumed item visible during its buy/redeem
// animation (e.g. the voucher card while the redeem juice_up plays).
bool automated_event_is_active(int event_id);

// ============================================================================
//  Animation Events
// ============================================================================

// #856: 64 slots — scoring with 5 jokers queues ~30 events (enhancements,
// editions, joker effects); on overflow the oldest event is force-completed
// instead of dropping the new one.
#define MAX_EVENTS  64

struct Position
{
    float x, y;
};

// types.h owns the definition; the animation events only hold a pointer (#1596).
struct Card;

// Animation event (defined here so per-file .o builds can declare g_events)
struct Event
{
    bool active;

    int type, sub_type;
    int card_location;
    int card_index;
    struct Position position;
    double number;
    int duration;
    int current_time;
    int start_delay;  // floater hold frames before appearing (#441)
    float start_value, end_value;
    float *value_pointer;
    struct DrawObject *draw;
    struct Card *card;          // #1596: EVENT_FLIP_CARD — the card whose face swaps
    char text[24];              // formatted floater text (EVENT_SHOW_NUMBER)
    unsigned int seq;           // #856: insertion order, oldest-first eviction
                                // (#1061: unsigned so the oldest pick survives
                                // the 2^32-insert seq wrap)
    float juice_scale_amt, juice_rot_amt; // #914: post-wrapper juice amplitudes
};

#define EVENT_MOVE_CARD             0
#define EVENT_ARRANGE_CARDS         1
#define EVENT_POP_UP_CARD           2
#define EVENT_SHOW_NUMBER           3
#define EVENT_SHAKE                 4
#define EVENT_INTERPOLATE_VALUE     5
#define EVENT_POP                   6
#define EVENT_JUICE                 7
#define EVENT_DISSOLVE              8
#define EVENT_EXPLODE               9
#define EVENT_SHATTER               10
#define EVENT_FLIP_CARD 11

#define EVENT_TYPE_COUNT 12

#define EVENT_CARD_LOCATION_HAND          1
#define EVENT_CARD_LOCATION_PLAYED        2
#define EVENT_CARD_LOCATION_JOKER         3
#define EVENT_CARD_LOCATION_CONSUMABLES   4
#define EVENT_CARD_LOCATION_SHOP_SINGLES  5
#define EVENT_CARD_LOCATION_BOOSTER_ITEMS 6

void event_init();
void event_run();
int event_add(int type, int sub_type, int card_location, int card_index, float position_x, float position_y, int duration);
int event_add_show_number(double number, int card_index, int card_location, int number_type, int duration);
int event_add_show_number_joker(double number, int joker_index, int number_type, int duration);
int event_add_shake_joker(int joker_index, int duration);
int event_add_shake_item(struct DrawObject *draw, int duration);
int event_add_pop_joker(int joker_index, int duration);

// #2122: game_remove_joker() calls this after shifting the rail, so live
// pop/shake events stop pointing at a joker that moved (or at one that is
// gone). Declared here rather than in entity_event.c because game_items.c
// needs it and this is the events header it already includes.
void event_remove_joker_indexed(int removed_index);

// #2876: a value array shifted underneath an animation event leaves the event
// aiming at the slot rather than the occupant (the shop booster shelf compacts
// by memcpy'ing the tail down). Deactivate every active event whose target
// DrawObject lies inside [base, base + bytes) and clear its target so no later
// frame can write through an address that now belongs to a different object.
void event_cancel_draws_in_range(const void *base, size_t bytes);

// #2131: name the joker an event is aimed at, from a DrawObject* the caller
// already holds. The event_add_* paths that take a bare pointer call this
// instead of leaving card_location/card_index unset, so a joker-rail event
// follows the rail through event_remove_joker_indexed(). Returns -1 when the
// pointer is not a live joker's draw, leaving the event unlocated (it then
// animates exactly as it did before).
int event_bind_joker_draw(struct Event *event, struct DrawObject *draw);
int event_add_pop_item(struct DrawObject *draw, int duration);
int event_add_interpolate_value(float *value, float start_y, float end_y, int duration);

// #2475: one clock per sequence. `card_motion_clock_scale()` is the factor
// between a frame of wall time and a frame of motion — GAMESPEED itself, so a
// 4x setting integrates four 1/60 steps per frame and a 0.5x setting half of
// one. Before this the spring always ran on real time, so at 4x the numbers
// advanced four times faster than the cards and at 0.5x they finished while a
// card was still gliding — half-applied scaling.
//
// #2499: it is derived from the SETTINGS speed, not from `g_current_speedup`.
// That global is the *count* clock — its reciprocal — and `inc_score_count()`
// decays it 0.8x every six scoring increments (down to SPEEDUP_MIN) so the
// scoring numbers accelerate as the hand counts. Reading it here made card
// motion accelerate with them, which is a motion-feel change the card-transform
// spec excludes.
//
// This is the tree's ONLY derivation of a speed factor: the sequence seeds its
// count clock from its reciprocal (`g_current_speedup = 1.0f /
// card_motion_clock_scale()`, in `events_actions_generic.c` and
// `events_score.c`), so waits and motion start from the same number and only
// the count ramp separates them afterwards. There used to be two builders that
// disagreed about the ceiling, and a duplicate SPEEDUP_MIN.
#define SEQUENCE_SPEED_MIN 0.25f // widest GAMESPEED factor shipped (4x, #1065)
#define SEQUENCE_SPEED_MAX 4.0f  // the slowest shipped GAMESPEED factor (0.5x is inverted below)
float card_motion_clock_scale(void);

// The count clock's one step: called once per scoring increment. Decays
// `g_current_speedup` by 0.8x every sixth increment (floor `SPEEDUP_MIN`), which
// SHORTENS the scoring sequence's waits. Motion does not read that global, so
// this ramp moves no card — see `card_motion_clock_scale()` above.
void inc_score_count(void);

// The two questions a stage boundary asks about the motion it started.
//
// `move_springs_idle(location)` — every card there has parked: no pending
// spring delay, and both springs are inside the settle dead zone.
// `card_motion_idle(location)` — the above AND no motion event (pop, flip,
// juice, dissolve, shake, shatter, explode) still owns a painted card there.
// A card at alpha 0 is not painted, so its position no longer has to arrive —
// that is what lets the sweep's off-screen move end when its dissolve ends.
bool move_springs_idle(int card_location);
bool card_motion_idle(int card_location);

// #841: flip on use (reference card.lua use flow) — the card turns edge-on
// and back (scale 1→0.15→1) while sweeping 360°. Fixed 16 frames (0.27 s).
// No-op under reduced_motion and on NULL draw. #2474: writes the motion channels
// draw->flip_scale / draw->flip_angle (composed at draw); it never writes the
// base scale/angle, so a scored row's fan survives the pop.
int event_add_pop_up_card(struct DrawObject *draw);

// #1596: flip-on-reveal — the deal. A card leaves G.deck face-down (the deck
// area forces every card to its back, cardarea.lua:412-415) and
// `CardArea:emplace` flips it face-up as it lands (cardarea.lua:38-40), which
// is the pinch of §5.4 (card.lua:4115-4144) with the sprite face swapping at
// the minimum. The port drew dealt cards face-up from the start, so the reveal
// had no animation to run. Same scale 1→0.15→1 dip + 360° sweep as the use-flip
// (EVENT_POP_UP_CARD), but this one owns the card: `facing` swaps at the pinch
// minimum and the card is left face-up when the event completes (or is evicted).
// 18 frames = 0.3 s at 60 fps. reduced_motion → instant face-up: the reveal
// itself cannot be skipped (a face-down card in hand would be unplayable), only
// its animation, so the card is turned up here and no event is queued.
#define FLIP_CARD_FRAMES 18
int event_add_flip_card(struct Card *card);

// #914: the universal pulse — Balatro juice_up (§5.1, card.lua:4335-4340).
// amount / rot_amount are the CARD-WRAPPER inputs (as the reference call sites
// pass them): scale amplitude = amount·0.4 (0.11 if amount == 0), rotation
// amplitude = ±0.4·rot_amount with random sign (±0.16 random if rot_amount == 0).
// Fixed 0.4 s duration. No-op under reduced_motion (moveable.lua:251).
// Writes draw->juice_scale / draw->juice_angle; draw paths compose them.
int event_add_juice(struct DrawObject *draw, float amount, float rot_amount);

// #918: dissolve / materialize burn (§5.2, card.lua:2132-2215). PSP has no
// 'dissolve' shader mask, so the C approximation animates draw->burn_scale
// (1.0→0.6 shrink for dissolve-out, 0.6→1.0 grow for materialize-in; #2474: a
// motion multiplier composed at draw, not the base scale) and draw->alpha
// (fade over the last 0.3 s of the burn out, first 0.3 s of the burn in),
// plus the draw->dissolve field (0..1) for a future overlay. Linear easing.
// materialize = 0 → dissolve-out, 42 frames (0.7 s); = 1 → materialize-in,
// 36 frames (0.6 s). No-op under reduced_motion. The caller removes the item
// after a dissolve-out (event completes with alpha 0); materialize-in restores
// burn_scale 1.0 / alpha 1.0 / dissolve 0 on completion.
#define DISSOLVE_FRAMES    42 // 0.7 s dissolve-out at 60 fps
#define MATERIALIZE_FRAMES 36 // 0.6 s materialize-in at 60 fps

// #914: juice_up kick duration — 0.4 s at 60 fps (moveable.lua:254).
// Shared so call sites can hold the target visible for the whole kick (#977).
#define JUICE_DURATION_FRAMES 24
int event_add_dissolve(struct DrawObject *draw, int materialize);

// #997: booster contents materialize over 1.5·GAMESPEED = 0.9 s at 60 fps
// (card.lua:1797 start_materialize({WHITE, WHITE}, nil, 1.5·GS)) — longer than
// the default 0.6 s, matching the BLIND_OPEN_EMPLACE_WAIT hold (54 frames).
// Variant of event_add_dissolve with an explicit frame count; the default
// wraps with the standard MATERIALIZE_FRAMES / DISSOLVE_FRAMES.
#define BOOSTER_MATERIALIZE_FRAMES 54
int event_add_dissolve_dur(struct DrawObject *draw, int materialize, int frames);

// #921: explode rip (§3 row 10 / §5.3, card.lua:1975-2069) — the booster-open
// shake. 78 frames (1.3 s at 60 fps). Each frame drives draw->juice_angle with
// the three-oscillator wiggle (5 / 41.15 / 67.12 rad/s) ramped by explode
// progress percent (0→1), draw->juice_scale grows to 1+scale_amp, and
// draw->alpha fades out over the last 10 % (dissolve →1 at 1.0×) so the pack
// burns away. At ~0.9× the event fires the one-shot particle burst + screen
// shake + explosion SFX itself (has the draw position). No-op under
// reduced_motion — the caller keeps its own hide path for that case.
#define EXPLODE_FRAMES 78 // 1.3 s at 60 fps (card.lua:1975)
// §5.2 explode burst: pulse 30 / scale 0.6 / speed 15 / life 0.5 (card.lua:2025)
#define EXPLODE_BURST_PARTICLE_COUNT 30
#define EXPLODE_BURST_SCALE          0.6f
#define EXPLODE_BURST_SPEED          15.0f
#define EXPLODE_BURST_LIFE_SECS      0.5f
int event_add_explode(struct DrawObject *draw, float rot_amp, float scale_amp);

// #998: glass-card shatter (§3 row 11, card.lua:2081-2130). 42 frames (0.7 s).
// dissolve 0→1 over the first 0.5× (0.35 s), alpha fades with it (no shader
// mask, so the alpha burn carries the dissolve — same convention as
// EVENT_DISSOLVE), burn_scale shrinks 1.0→0.6. At ~0.1× the event fires the one-shot
// pale-white shard burst (has the draw position). The caller removes the card
// at ~0.55× (0.385 s) once the burn reads "gone". No-op under reduced_motion.
// §5.2 shatter burst: scale 0.3 / speed 4 / life 0.5 (card.lua:2101)
#define SHATTER_FRAMES 42 // 0.7 s at 60 fps
#define SHATTER_BURST_PARTICLE_COUNT 14
#define SHATTER_BURST_SCALE          0.3f
#define SHATTER_BURST_SPEED_MIN      2.5f
#define SHATTER_BURST_SPEED_MAX      4.0f
#define SHATTER_BURST_LIFE_SECS      0.5f
int event_add_shatter(struct DrawObject *draw);

void score_floater_stack_reset(void);
