#include <stdio.h>
#include <assert.h>
#include <math.h>
#include "global.h"

int main(void)
{
    float pos;

    /* Branch where item_count * item_width > width */
    pos = game_util_get_item_position(0, 3, 10.0f, 200.0f, 120.0f);
    assert(fabsf(pos - 10.0f) < 1e-6f);

    pos = game_util_get_item_position(1, 3, 10.0f, 200.0f, 120.0f);
    assert(fabsf(pos - (10.0f + 40.0f)) < 1e-6f);

    /* Branch where item_count * item_width <= width */
    pos = game_util_get_item_position(0, 2, 0.0f, 100.0f, 20.0f);
    float expected = 0.0f - (20.0f / 2.0f) + (1) * 100.0f / (2.0f + 1.0f);
    assert(fabsf(pos - expected) < 1e-5f);

    /* #2128: item_count == 1 with an item wider than the rail took the divide
     * branch and computed 0 * (width - item_width) / 0 = NaN. The guard added
     * to util_deck.c routes it to the even-spacing branch instead, so assert
     * the result is finite AND equals what that branch computes — a finite
     * value alone would pass a wrong-but-plausible number. */
    pos = game_util_get_item_position(0, 1, 10.0f, 50.0f, 120.0f);
    assert(isfinite(pos));
    float single = 10.0f - (120.0f / 2.0f) + (0 + 1) * 50.0f / (1.0f + 1.0f);
    assert(fabsf(pos - single) < 1e-5f);

    /* A wider rail at count == 1 was always safe (the else branch), and must
     * stay byte-identical: the guard must not move positions that already
     * worked. */
    pos = game_util_get_item_position(0, 1, 10.0f, 200.0f, 20.0f);
    assert(fabsf(pos - (10.0f - 10.0f + 1.0f * 200.0f / 2.0f)) < 1e-5f);

    /* The guard's exact bound, not merely its presence: count == 2 with wide
     * items must still take the divide branch. A guard written `> 2` instead
     * of `> 1` leaves every test above passing while shifting the second item
     * from 10.0 to 16.67 — so this case exists to make the bound load-bearing. */
    pos = game_util_get_item_position(0, 2, 10.0f, 200.0f, 120.0f);
    assert(fabsf(pos - 10.0f) < 1e-5f);
    pos = game_util_get_item_position(1, 2, 10.0f, 200.0f, 120.0f);
    assert(fabsf(pos - (10.0f + 1.0f * (200.0f - 120.0f) / 1.0f)) < 1e-5f);

    /* Every real caller's shape, at the count each one uses. These all took
     * the divide branch before and must still: the guard is item_count > 1,
     * not a change of branch. */
    pos = game_util_get_item_position(0, 8, 40.0f, 240.0f, 34.0f); /* joker rail, 8 jokers */
    assert(fabsf(pos - 40.0f) < 1e-5f);
    pos = game_util_get_item_position(7, 8, 40.0f, 240.0f, 34.0f);
    assert(fabsf(pos - (40.0f + 7.0f * (240.0f - 34.0f) / 7.0f)) < 1e-4f);

    pos = game_util_get_item_position(0, 2, 20.0f, 276.0f, 25.5f); /* deck info, per suit */
    assert(isfinite(pos));

    /* count == 0 must stay finite too — the loop that calls this never runs,
     * so a caller passing a zero count is defensive, not idiomatic. */
    pos = game_util_get_item_position(0, 0, 10.0f, 50.0f, 120.0f);
    assert(isfinite(pos));

    printf("OK: layout unit tests passed\n");
    return 0;
}
