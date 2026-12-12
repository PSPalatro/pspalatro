#ifndef TEST_INPUT_MATRIX_PREAMBLE_H
#define TEST_INPUT_MATRIX_PREAMBLE_H

#include <stdbool.h>

/* Force-included (-include) into every TU of the test_input_matrix target.
 *
 * The unity build supplies these via include order (static predicates from
 * util_shop.c, g_runinfo_scroll from screen/runinfo.c); separate TU
 * compilation cannot see them, so declare them here. The strong definitions
 * live in test_input_matrix.c. */

extern bool shop_booster_item_avail(int i, void *ctx);
extern bool shop_item_avail(int i, void *ctx);
extern bool shop_booster_avail(int i, void *ctx);
extern int g_runinfo_scroll;

#endif
