/* booster_open_beat.h — the opening beat for a booster pack (#2034, step 2 of #1782).
 *
 * WHAT THIS IS
 * Opening a pack currently lands on a screen that is already fully laid out.
 * There is no moment. The reference stages it: sealed pack centred, tear, cards
 * fan out, reveal row. This is the state machine for the part that was missing —
 * the beat BEFORE the reveal row, which already works.
 *
 * WHY IT IS ITS OWN MODULE
 * Two reasons, both load-bearing rather than tidiness.
 *
 * 1. The reveal tick already exists and is not to be replaced. `booster_reveal_tick`
 *    was added (#313) so slot 9's capture is deterministic: 15 frames per item,
 *    so a golden capture lands on the same pixels every run. #1806 built on that.
 *    A second timer would not be a second timer — it would be a second clock that
 *    does not agree with the one the capture reads, and the determinism #1806
 *    established would be the first thing to go. So the beat is a *phase derived
 *    from the existing tick*, not a new counter.
 *
 * 2. The reveal condition is duplicated in two renderers (screen/booster.c and
 *    draw_gameplay.c) and both must agree, and the host test suite cannot link
 *    either — they pull in the UI tree. So the arithmetic lives here as pure
 *    functions over a tick, and both renderers call them. That is what lets the
 *    test assert the real thing rather than a copy of it.
 *
 * THE BEAT
 * Three phases over one tick:
 *
 *   SEALED  — the pack is closed and centred. Nothing revealed, input swallowed:
 *             the player pressed something to get here, and honouring that same
 *             press now would consume the pack before it opened.
 *   TEARING — the tear/open transition. Still nothing revealed.
 *   OPEN    — the reveal row, which is the pre-existing per-item stagger.
 *
 * The reveal row's own schedule is UNCHANGED: item i is revealed at
 * `(i + 1) * BOOSTER_REVEAL_FRAMES` exactly as before. The beat is prefixed to it,
 * not woven through it, so every golden captured against the old schedule still
 * describes the same frames — they are just captured later in the beat. That is
 * what keeps #1806's determinism intact, and it is why these constants are the
 * only new numbers in the reveal path.
 */

#ifndef BOOSTER_OPEN_BEAT_H
#define BOOSTER_OPEN_BEAT_H

/* Frames per item for the reveal row. Matches BOOSTER_REVEAL_FRAMES in
 * screen/booster.c and draw_gameplay.c — kept in one place here so the three
 * copies cannot drift, which is the exact failure #1846 and #2024 were about. */
#define BOOSTER_BEAT_REVEAL_FRAMES 15

/* #2034: the sealed pack holds before anything moves. Long enough to read as a
 * deliberate beat rather than a dropped frame; short enough that a player who
 * just spent money is not waiting. */
#define BOOSTER_BEAT_SEALED_FRAMES 30

/* #2034: the tear/open transition. */
#define BOOSTER_BEAT_TEAR_FRAMES 20

/* Total frames before the first item begins revealing. */
#define BOOSTER_BEAT_OPEN_FRAMES (BOOSTER_BEAT_SEALED_FRAMES + BOOSTER_BEAT_TEAR_FRAMES)

enum BoosterBeatPhase { BOOSTER_BEAT_SEALED = 0, BOOSTER_BEAT_TEARING = 1, BOOSTER_BEAT_OPEN = 2 };

/* Which phase a given tick is in.
 *
 * Negative ticks (the pre-tick state, and what `input_game.c:639` writes when the
 * player skips) are SEALED rather than OPEN: "not yet started" and "just
 * finished" must not be the same answer, or a negative tick would render the
 * reveal row. See booster_beat_tick_for_skip() for why the skip writes a large
 * value rather than a negative one. */
static inline enum BoosterBeatPhase booster_beat_phase(int tick) {
    if (tick < BOOSTER_BEAT_SEALED_FRAMES)
        return BOOSTER_BEAT_SEALED;
    if (tick < BOOSTER_BEAT_OPEN_FRAMES)
        return BOOSTER_BEAT_TEARING;
    return BOOSTER_BEAT_OPEN;
}

/* Has the beat finished? The gate the renderers and the input handler both ask,
 * so "is the beat over" has exactly one answer in the codebase. */
static inline int booster_beat_is_open(int tick) {
    return booster_beat_phase(tick) == BOOSTER_BEAT_OPEN;
}

/* Should input be swallowed this frame?
 *
 * A deliberate decision, and the opposite of the usual default: during the beat
 * the pack handler returns without acting. The player pressed a button to open
 * the pack, and if that same press — or the tail of a held one — is honoured
 * while the pack is still sealed, CROSS spends the pack before the player has
 * seen what is in it, and CIRCLE backs out of a screen that had not appeared.
 *
 * Skippable instead would also be defensible, but SQUARE already means "skip"
 * on this screen (`input_game.c:638`), so the beat is skippable *by the binding
 * that already exists* rather than by inventing one. Both paths are asserted in
 * the test. */
static inline int booster_beat_input_swallowed(int tick) {
    return !booster_beat_is_open(tick);
}

/* Has item `idx` revealed by this tick?
 *
 * The reveal row's own stagger, offset by the beat's length. At the moment the
 * beat ends (tick == BOOSTER_BEAT_OPEN_FRAMES) no item has revealed yet, and the
 * first reveals one full BOOSTER_BEAT_REVEAL_FRAMES later — so the row still
 * staggers, it just starts after the tear. This is deliberately identical to the
 * old expression's shape, `tick >= (idx + 1) * FRAMES`, with the beat added,
 * which is what keeps a golden captured against the old schedule valid. */
static inline int booster_beat_item_revealed(int tick, int idx) {
    int since_open = tick - BOOSTER_BEAT_OPEN_FRAMES;
    if (since_open < 0)
        return 0;
    return since_open >= (idx + 1) * BOOSTER_BEAT_REVEAL_FRAMES;
}

/* Are all items revealed? Drives the skip-all affordance and the "done" state. */
static inline int booster_beat_all_revealed(int tick, int item_count) {
    for (int i = 0; i < item_count; i++) {
        if (!booster_beat_item_revealed(tick, i))
            return 0;
    }
    return 1;
}

/* The tick SQUARE jumps to, to skip the beat AND the remaining reveal.
 *
 * Deliberately large rather than negative. `input_game.c` writes 999 to skip the
 * reveal; a negative tick would be "before the beat began", which booster_beat_phase
 * maps to SEALED — the opposite of skip. 999 is past the end of every reveal the
 * pack can hold (MAX_BOOSTER_SLOTS items at 15 frames each is well under it) and
 * matches the value already in the file, so the existing skip binding keeps
 * working and now also cuts the beat. */
#define BOOSTER_BEAT_SKIP_TICK 999

/* BOOSTER_BEAT_COMPLETE_TICK — the tick at which the beat has finished and the
 * panel behaves exactly as it did before #2034: input live, reveal row staged,
 * SQUARE only fast-forwarding the remaining stagger.
 *
 * This exists for TESTS, and its value is deliberately the FIRST tick of the
 * open phase rather than the last tick of the tear. A test that wants "the beat
 * is over" should sit at the earliest such moment, so that any future widening
 * of the beat fails loudly instead of quietly being absorbed. It is not the skip
 * tick: BOOSTER_BEAT_SKIP_TICK skips the reveal stagger too, and a test about
 * selection must not silently skip 50 frames of ceremony to get there. */
#define BOOSTER_BEAT_COMPLETE_TICK BOOSTER_BEAT_OPEN_FRAMES

/* 0..1 progress through the tear, for the transition. Returns 0 outside it so a
 * renderer can use it unconditionally without branching. */
static inline float booster_beat_tear_progress(int tick) {
    if (tick <= BOOSTER_BEAT_SEALED_FRAMES)
        return 0.0f;
    if (tick >= BOOSTER_BEAT_OPEN_FRAMES)
        return 1.0f;
    return (float)(tick - BOOSTER_BEAT_SEALED_FRAMES) / (float)BOOSTER_BEAT_TEAR_FRAMES;
}

#endif /* BOOSTER_OPEN_BEAT_H */