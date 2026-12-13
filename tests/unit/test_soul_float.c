/* Soul / legendary float host test (soul_float.c) — #919, §1.3.
 *
 * Reference (card.lua:4505-4525), ms/mr additive (prep_draw(obj, 1+ms, mr)):
 *   Soul:      scale = 0.05+0.05·sin(1.8t) + 0.07·sin(14π·frac(t))·(1−frac(t))³
 *              rotate = 0.10·sin(1.219t)   + 0.07·sin(5π·t)·(1−frac(t))²
 *              my = 0.1 + 0.03·sin(1.8t)
 *   Legendary: scale = 0.07+0.02·sin(1.8t)  (kick terms ×0.00)
 *              rotate = 0.05·sin(1.219t)
 *              my = 0.1 + 0.03·sin(1.8t)
 *
 * Checks:
 *   (a) Soul heartbeat: the 14π·frac(t) kick peaks just after each whole
 *       second (frac=1/28) and its magnitude exceeds the base breathe
 *       amplitude (0.05); mid-second (frac=0.5) the kick is ~0.
 *   (b) Legendary has NO kick — scale stays 0.07±0.02 with exactly the
 *       breathe width; the kick term is 0 by construction.
 *   (c) Ranges sane: Soul scale ∈ [−0.07, 0.17], rot ∈ [−0.17, 0.17],
 *       y_off ∈ [0.07, 0.13]; legendary scale ∈ [0.05, 0.09], rot ∈ [−0.05, 0.05].
 *   (d) Gates: move_cards OFF / freeze ON / reduced_motion ON → identity.
 *   (e) Classification: is_soul / is_legendary correct for all 6 items +
 *       negative cases (Hologram is NOT legendary).
 */
#include <stdio.h>
#include <assert.h>
#include <math.h>
#include "global.h"
#include "soul_float.h"

#define PI 3.14159265358979f

static void check_identity(bool legendary)
{
    float s, r, y;
    game_soul_float(1.2345f, legendary, &s, &r, &y);
    assert(s == 0.0f && r == 0.0f && y == 0.0f);
}

/* #2868: The Soul's pool must be exactly the legendaries the table knows.
 * It was a hand-written four, so Perkeo could never be created and the other
 * four were each 1/4 instead of 1/5. */
static void test_legendary_pool_matches_the_table(void) {
    printf("── test_legendary_pool_matches_the_table ──\n");

    int pool[8];
    int n = game_legendary_pool(pool, 8);
    assert(n > 0);

    int expected = 0;
    for (int t = 0; t < JOKER_TYPE_COUNT; t++) {
        if (!game_is_legendary_joker(t))
            continue;
        expected++;
        int found = 0;
        for (int i = 0; i < n; i++)
            if (pool[i] == t)
                found = 1;
        assert(found);
    }
    assert(n == expected);

    for (int i = 0; i < n; i++) {
        assert(game_is_legendary_joker(pool[i]));
        for (int j = i + 1; j < n; j++)
            assert(pool[i] != pool[j]);
    }
    printf("PASS: %d legendaries in the pool and %d in the table, same set, no duplicates\n", n, expected);
}

int main(void)
{
    printf("── soul float (#919) ──\n");

    g_settings.move_cards = true;
    g_freeze_cards = false;
    g_settings.reduced_motion = false;

    /* (a) Soul heartbeat — kick peaks just after each whole second. The
     * breathe-only ceiling is 0.05+0.05 = 0.10; with the kick it must
     * exceed the breathe amplitude (0.05) at frac = 1/28. */
    {
        float min_kick = 1.0f;
        for (int k = 1; k <= 3; k++) {
            float t = (float)k + 1.0f / 28.0f; /* sin(14π·frac)=1, env=(27/28)³ */
            float s, r, y;
            game_soul_float(t, false, &s, &r, &y);
            float breathe = 0.05f + 0.05f * sinf(1.8f * t);
            float kick = s - breathe; /* isolated 0.07·sin(14π·frac)·(1−frac)³ */
            assert(kick > 0.05f);     /* > base breathe amplitude (0.05) */
            if (kick < min_kick) min_kick = kick;
            printf("  kick@t=%.4f: total %.4f, kick %.4f (>0.05 breathe amp)\n", t, s, kick);
        }
        /* mid-second (frac = 0.5) the kick envelope/sine vanishes */
        float s, r, y;
        game_soul_float(1.5f, false, &s, &r, &y);
        float kick_mid = s - (0.05f + 0.05f * sinf(1.8f * 1.5f));
        assert(fabsf(kick_mid) < 0.01f);
        printf("  kick@t=1.5 (frac=0.5): %.4f ≈ 0\n", kick_mid);
        (void)min_kick;
    }
    printf("PASS: Soul 1Hz heartbeat kick exceeds breathe near each whole second\n");

    /* (b) Legendary has NO kick — breathe-only width 0.04 and the kick term
     * is exactly 0 (even at the Soul's kick peak sample). */
    {
        float lo = 1.0f, hi = -1.0f;
        for (int i = 0; i <= 180; i++) {
            float t = i / 60.0f; /* 3 s @ 60 Hz */
            float s, r, y;
            game_soul_float(t, true, &s, &r, &y);
            assert(s >= 0.0499f && s <= 0.0901f); /* 0.07 ± 0.02 */
            assert(r >= -0.0501f && r <= 0.0501f); /* ±0.05 rad */
            assert(y >= 0.0699f && y <= 0.1301f);  /* 0.1 ± 0.03 */
            if (s < lo) lo = s;
            if (s > hi) hi = s;
        }
        assert(hi - lo > 0.039f && hi - lo < 0.041f); /* breathe width only */
        float s, r, y;
        game_soul_float(1.0f + 1.0f / 28.0f, true, &s, &r, &y);
        float kick = s - (0.07f + 0.02f * sinf(1.8f * (1.0f + 1.0f / 28.0f)));
        assert(fabsf(kick) < 1e-6f); /* kick coefficient is ×0.00 */
        printf("  legendary scale range %.4f..%.4f (width %.4f ≈ 0.04, no kick)\n", lo, hi, hi - lo);
    }
    printf("PASS: legendary has no kick, gentle 0.07±0.02 breathe only\n");

    /* (c) Soul ranges: 0.05±0.05±0.07·(0..1) → [−0.07, 0.17]; rot ±0.17;
     * y_off 0.1±0.03. */
    {
        float slo = 1.0f, shi = -1.0f, rlo = 1.0f, rhi = -1.0f, ylo = 1.0f, yhi = -1.0f;
        for (int i = 0; i <= 180; i++) {
            float t = i / 60.0f;
            float s, r, y;
            game_soul_float(t, false, &s, &r, &y);
            assert(s >= -0.0701f && s <= 0.1701f);
            assert(r >= -0.1701f && r <= 0.1701f);
            assert(y >= 0.0699f && y <= 0.1301f);
            if (s < slo) slo = s;
            if (s > shi) shi = s;
            if (r < rlo) rlo = r;
            if (r > rhi) rhi = r;
            if (y < ylo) ylo = y;
            if (y > yhi) yhi = y;
        }
        printf("  soul scale %.4f..%.4f rot %.4f..%.4f y %.4f..%.4f\n", slo, shi, rlo, rhi, ylo, yhi);
    }
    printf("PASS: Soul ranges within [−0.07,0.17]/[−0.17,0.17]/[0.07,0.13]\n");

    /* (d) gates → identity, for both variants */
    g_settings.move_cards = false;
    g_freeze_cards = false;
    g_settings.reduced_motion = false;
    check_identity(false);
    check_identity(true);
    g_settings.move_cards = true;
    g_freeze_cards = true;
    check_identity(false);
    check_identity(true);
    g_freeze_cards = false;
    g_settings.reduced_motion = true;
    check_identity(false);
    check_identity(true);
    g_settings.reduced_motion = false;
    printf("PASS: move_cards OFF / freeze ON / reduced_motion ON → identity\n");

    /* (e) classification */
    assert(game_is_soul_item(ITEM_TYPE_SPECTRAL, SPECTRAL_TYPE_SOUL));
    assert(!game_is_soul_item(ITEM_TYPE_TAROT, SPECTRAL_TYPE_SOUL));
    assert(!game_is_soul_item(ITEM_TYPE_SPECTRAL, SPECTRAL_TYPE_DEJA_VU));
    assert(!game_is_soul_item(ITEM_TYPE_SPECTRAL, SPECTRAL_TYPE_COUNT));
    assert(!game_is_soul_item(ITEM_TYPE_JOKER, 0));
    assert(!game_is_soul_item(ITEM_TYPE_CARD, 0));
    printf("PASS: is_soul — true for (SPECTRAL, SOUL), false otherwise\n");

    assert(game_is_legendary_joker(JOKER_TYPE_CANIO));
    assert(game_is_legendary_joker(JOKER_TYPE_TRIBOULET));
    assert(game_is_legendary_joker(JOKER_TYPE_YORICK));
    assert(game_is_legendary_joker(JOKER_TYPE_CHICOT));
    assert(game_is_legendary_joker(JOKER_TYPE_PARKEO));
    assert(!game_is_legendary_joker(JOKER_TYPE_HOLOGRAM)); /* uncommon, not legendary */
    assert(!game_is_legendary_joker(JOKER_TYPE_JOKER));
    assert(!game_is_legendary_joker(9999));                /* out of range */
    printf("PASS: is_legendary — the 5 legendaries true, Hologram/others false\n");

    test_legendary_pool_matches_the_table();

    printf("OK: soul float\n");
    return 0;
}
