/*
 * test_quant_parity.c — GH #1326
 *
 * Three paths turn 8-bit art into PSP ABGR4444: the runtime
 * (src/quant.c, called by graphics.c and the archive decoder), the build-path
 * baker (tools/build_textures.py, whose carrays are compiled into the EBOOT)
 * and the legacy hand-baker (tools/convert_assets.py). They used to disagree —
 * the baker feeding the device quantised with a plain >> 4 while the runtime
 * dithered — and build_textures.py's docstring called the outputs
 * "byte-identical".
 *
 * This test recomputes one gradient fixture through the shipped C code and
 * through the single Python implementation both bakers import
 * (tools/texture_quant.py, via tests/unit/quant_ref.py) and requires identical
 * output on both the dithered and the plain path. quant_ref.py additionally
 * fails if either baker re-defines its own quantiser.
 *
 * #1641 adds the flat-fill half: a fixture patch of a colour that is not
 * 4444-representable (#17191b) must come out as ONE level — that is the grid
 * #1635 reported on every solid UI fill — while the gradient around it still
 * dithers. The neighbours the rule reads are passed exactly as the runtime
 * loader does it (src/graphics.c: the texel to the left and above; the texel
 * itself where the region has none).
 *
 * Run from tests/unit (the suite harness does); the repo root is located by
 * walking up for tools/texture_quant.py.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "quant.h"

#define FIXTURE_W 64
#define FIXTURE_H 32
#define FIXTURE_N (FIXTURE_W * FIXTURE_H)
/* 4 hex digits per pixel, plus the newline fgets leaves in place */
#define HEX_MAX (FIXTURE_N * 4 + 8)

/* #1641: the flat patch, and the interior of it that has flat neighbours on
 * all four sides. 16x16 of #17191b, interior 14x14 — every one of the 16 Bayer
 * phases occurs in the interior. */
#define FLAT_X0 8
#define FLAT_X1 24
#define FLAT_Y0 8
#define FLAT_Y1 24
#define FLAT_INTERIOR ((FLAT_X1 - FLAT_X0 - 2) * (FLAT_Y1 - FLAT_Y0 - 2))
#define FLAT_R 0x17u
#define FLAT_G 0x19u
#define FLAT_B 0x1Bu
#define FLAT_A 0xFFu
#define FLAT_WORD ((FLAT_A << 24) | (FLAT_B << 16) | (FLAT_G << 8) | FLAT_R)

/* Deterministic fixture: gradient ramps for the dither, exact-4444 pixels for
 * the fast path, a flat non-4444 patch for the #1641 rule, and the 0/255
 * extremes for the clamps. Mirrors gen_fixture() in tests/unit/quant_ref.py —
 * the two are a pair, change them together. */
static void gen_fixture(uint8_t *rgba) {
    for (int idx = 0; idx < FIXTURE_N; idx++) {
        int x = idx % FIXTURE_W, y = idx / FIXTURE_W;
        int r, g, b, a;
        if (idx == 0) {
            r = g = b = a = 0;
        } else if (idx == 1) {
            r = g = b = a = 255;
        } else if (x >= FLAT_X0 && x < FLAT_X1 && y >= FLAT_Y0 && y < FLAT_Y1) {
            r = FLAT_R;
            g = FLAT_G;
            b = FLAT_B;
            a = FLAT_A;
        } else if (idx % 16 == 3) {
            /* already 4444-representable: k * 17, k = 0..15 */
            r = g = b = a = ((idx / 16) % 16) * 17;
        } else {
            r = x * 255 / (FIXTURE_W - 1);
            g = y * 255 / (FIXTURE_H - 1);
            b = (x + y) * 255 / (FIXTURE_W + FIXTURE_H - 2);
            a = (idx % 7 == 5) ? (x * 4) % 256 : 255;
        }
        rgba[4 * idx + 0] = (uint8_t)r;
        rgba[4 * idx + 1] = (uint8_t)g;
        rgba[4 * idx + 2] = (uint8_t)b;
        rgba[4 * idx + 3] = (uint8_t)a;
    }
}

/* ABGR 8888 word of one fixture pixel — the same packing graphics.c hands the
 * quantiser, and the one the flat-fill test compares. */
static uint32_t fixture_word(const uint8_t *rgba, int idx) {
    const uint8_t *px = &rgba[4 * idx];
    return ((uint32_t)px[3] << 24) | ((uint32_t)px[2] << 16) | ((uint32_t)px[1] << 8) | px[0];
}

static int is_already_4444(const uint8_t *px) {
    uint32_t word = ((uint32_t)px[3] << 24) | ((uint32_t)px[2] << 16) | ((uint32_t)px[1] << 8) | px[0];
    return (word & 0x0F0F0F0Fu) == ((word >> 4) & 0x0F0F0F0Fu);
}

static const char *find_repo_root(void) {
    static const char *CANDIDATES[] = {".", "..", "../..", "../../.."};
    static char probe[512];
    for (size_t i = 0; i < sizeof(CANDIDATES) / sizeof(CANDIDATES[0]); i++) {
        snprintf(probe, sizeof(probe), "%s/tools/texture_quant.py", CANDIDATES[i]);
        FILE *fp = fopen(probe, "rb");
        if (fp != NULL) {
            fclose(fp);
            return CANDIDATES[i];
        }
    }
    return NULL;
}

/* Runs quant_ref.py: two hex lines, dithered then plain. */
static int python_reference(const char *root, char *dithered, char *plain) {
    char cmd[1024];
    snprintf(cmd, sizeof(cmd), "python3 \"%s/tests/unit/quant_ref.py\" \"%s\" 2>/dev/null", root, root);
    FILE *p = popen(cmd, "r");
    if (p == NULL)
        return 0;
    int ok = fgets(dithered, HEX_MAX, p) != NULL && fgets(plain, HEX_MAX, p) != NULL;
    int status = pclose(p);
    if (!ok || status != 0)
        return 0;
    dithered[strcspn(dithered, "\r\n")] = '\0';
    plain[strcspn(plain, "\r\n")] = '\0';
    return dithered[0] != '\0' && plain[0] != '\0';
}

static int first_diff(const char *a, const char *b) {
    for (int i = 0; a[i] != '\0' && b[i] != '\0'; i++)
        if (a[i] != b[i])
            return i / 4;
    return (a[0] == '\0' || b[0] == '\0') ? 0 : -1;
}

/* Criterion 1 of #1641, as a property of the shipped function with no fixture
 * involved: a flat, non-4444-representable colour takes ONE level at every
 * Bayer phase when its neighbours are the same colour, and still dithers when
 * a neighbour differs (so the rule did not simply disable the dither). */
static int flat_fill_checks(void) {
    const uint32_t px = FLAT_WORD;
    const uint16_t plain = convert_8888_to_4444(px);
    const uint32_t other = 0xFFFFFFFFu;
    int lattice = 0, dithered = 0;

    /* The colour must NOT be 4444-representable: an exact colour would take the
     * plain path through the #1069 guard, and this check would pass without the
     * flat rule existing at all. #17191b is 23/25/27 — all between levels. */
    if ((px & 0x0F0F0F0Fu) == ((px >> 4) & 0x0F0F0F0Fu)) {
        fprintf(stderr, "FAIL: fixture colour is already 4444-exact — it cannot show the flat rule\n");
        return 1;
    }

    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            if (convert_8888_to_4444_dithered(px, x, y, px, px) != plain)
                lattice++;
            if (convert_8888_to_4444_dithered(px, x, y, other, px) != plain)
                dithered++;
        }
    }
    if (lattice != 0) {
        fprintf(stderr,
                "FAIL: flat fill — %d of 16 Bayer phases left the exact level "
                "(the 4x4 grid of #1635)\n",
                lattice);
        return 1;
    }
    if (dithered == 0) {
        fprintf(stderr, "FAIL: flat fill — a differing neighbour dithered no phase, "
                        "so the rule is not a neighbourhood test\n");
        return 1;
    }
    printf("  flat #17191b: 16/16 phases exact, %d/16 phases dithered when a neighbour differs\n", dithered);
    return 0;
}

int main(void) {
    const char *root = find_repo_root();
    if (root == NULL) {
        fprintf(stderr, "FAIL: repo root not found — run this suite from tests/unit\n");
        return 1;
    }

    static uint8_t rgba[FIXTURE_N * 4];
    static char c_dithered[HEX_MAX], c_plain[HEX_MAX], py_dithered[HEX_MAX], py_plain[HEX_MAX];
    int fails = 0, checks = 0, dithered_differs = 0, fast_path_pixels = 0, fast_path_bad = 0;
    int flat_interior = 0, flat_exact = 0;
    static const char *HEX = "0123456789abcdef";

    gen_fixture(rgba);

    if (!python_reference(root, py_dithered, py_plain)) {
        fprintf(stderr, "FAIL: python3/tests/unit/quant_ref.py produced no reference\n");
        fprintf(stderr, "  the quantisation reference needs python3 (the texture tools do too);\n");
        fprintf(stderr, "  run it directly to see the reason — it also fails when a baker grows\n");
        fprintf(stderr, "  its own quantiser again (the #1326 regression)\n");
        return 1;
    }

    for (int idx = 0; idx < FIXTURE_N; idx++) {
        const uint8_t *px = &rgba[4 * idx];
        uint32_t word = fixture_word(rgba, idx);
        int x = idx % FIXTURE_W, y = idx / FIXTURE_W;
        /* The neighbourhood the runtime loader passes: left and above, and the
         * texel itself where the region has none. */
        uint32_t left = (x > 0) ? fixture_word(rgba, idx - 1) : word;
        uint32_t up = (y > 0) ? fixture_word(rgba, idx - FIXTURE_W) : word;
        uint16_t d = convert_8888_to_4444_dithered(word, x, y, left, up);
        uint16_t p = convert_8888_to_4444(word);

        char *cd = &c_dithered[4 * idx];
        char *cp = &c_plain[4 * idx];
        cd[0] = HEX[(d >> 12) & 0xF]; cd[1] = HEX[(d >> 8) & 0xF];
        cd[2] = HEX[(d >> 4) & 0xF];  cd[3] = HEX[d & 0xF];
        cp[0] = HEX[(p >> 12) & 0xF]; cp[1] = HEX[(p >> 8) & 0xF];
        cp[2] = HEX[(p >> 4) & 0xF];  cp[3] = HEX[p & 0xF];

        if (d != p)
            dithered_differs++;
        if (is_already_4444(px)) {
            fast_path_pixels++;
            if (d != p)
                fast_path_bad++;
        }
        if (x >= FLAT_X0 + 1 && x < FLAT_X1 - 1 && y >= FLAT_Y0 + 1 && y < FLAT_Y1 - 1) {
            flat_interior++;
            if (d == p)
                flat_exact++;
        }
    }
    c_dithered[4 * FIXTURE_N] = '\0';
    c_plain[4 * FIXTURE_N] = '\0';

    printf("C runtime vs shared Python quantiser (repo root '%s')\n", root);

    checks += 2;
    if (strcmp(c_dithered, py_dithered) != 0) {
        fprintf(stderr, "FAIL: dithered path — src/quant.c != tools/texture_quant.py (first differing pixel %d)\n",
                first_diff(c_dithered, py_dithered));
        fails++;
    }
    if (strcmp(c_plain, py_plain) != 0) {
        fprintf(stderr, "FAIL: plain path — src/quant.c != tools/texture_quant.py (first differing pixel %d)\n",
                first_diff(c_plain, py_plain));
        fails++;
    }

    /* Non-vacuity guards: the fixture must exercise what it claims to. */
    checks += 2;
    if (dithered_differs == 0) {
        fprintf(stderr, "FAIL: fixture is degenerate — dithering changed no pixel, so the parity check proves nothing\n");
        fails++;
    }
    if (fast_path_pixels == 0 || fast_path_bad > 0) {
        fprintf(stderr, "FAIL: already-4444 fast path — %d pixels, %d of them dithered off their level\n",
                fast_path_pixels, fast_path_bad);
        fails++;
    }

    /* #1641: the flat patch must be one level, and it must be non-vacuous. */
    checks += 1;
    if (flat_exact != FLAT_INTERIOR) {
        fprintf(stderr,
                "FAIL: flat fill — %d of %d interior texels of the #17191b patch were dithered "
                "off their level (the 4x4 grid of #1635)\n",
                FLAT_INTERIOR - flat_exact, FLAT_INTERIOR);
        fails++;
    }
    checks += 1;
    if (flat_fill_checks() != 0)
        fails++;

    printf("  dithered %d px: %s\n", FIXTURE_N, strcmp(c_dithered, py_dithered) == 0 ? "match" : "MISMATCH");
    printf("  plain    %d px: %s\n", FIXTURE_N, strcmp(c_plain, py_plain) == 0 ? "match" : "MISMATCH");
    printf("  dither active on %d px, fast path on %d px (all exact)\n", dithered_differs, fast_path_pixels);
    printf("  flat patch interior %d px, %d exact\n", flat_interior, flat_exact);

    if (fails > 0) {
        printf("FAILED: %d of %d quantisation parity checks failed\n", fails, checks);
        return 1;
    }
    printf("OK: quantisation parity — src/quant.c == tools/texture_quant.py on %d px, %d checks\n", FIXTURE_N, checks);
    return 0;
}
