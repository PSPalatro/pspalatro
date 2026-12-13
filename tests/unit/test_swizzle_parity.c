/*
 * test_swizzle_parity.c — GH #1331
 *
 * The PSP GE texture swizzle lives in four places: src/swizzle.c
 * (swizzle_fast and swizzle_fast_16bit — byte-identical bodies) plus one copy
 * each in tools/build_textures.py and tools/convert_assets.py. Nothing pinned
 * them together, so a change to one baker would ship art that the runtime reads
 * transposed, and a change to the runtime would silently misread every carray.
 *
 * This test recomputes one deterministic buffer four ways and requires all four
 * byte sequences to be identical. The Python side is produced by
 * tests/unit/swizzle_ref.py, which executes the committed tool sources.
 *
 * Run from tests/unit (the suite harness does); the repo root is located by
 * walking up for tools/build_textures.py.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "swizzle.h"

static const struct {
    int w, h;
} SIZES[] = {{8, 8}, {16, 16}, {32, 8}, {8, 32}, {64, 16}};
#define NSIZES ((int)(sizeof(SIZES) / sizeof(SIZES[0])))
#define MAX_PIXELS (64 * 16)
/* 2 hex chars per byte, plus the trailing newline fgets leaves in place */
#define HEX_MAX (MAX_PIXELS * 2 * 2 + 8)

/* Deterministic, endian-free pixel source. Mirrors gen_pixels() in
 * tests/unit/swizzle_ref.py — the two are a pair, change them together. */
static void gen_pixels(uint16_t *px, int n) {
    uint32_t x = 1;
    for (int i = 0; i < n; i++) {
        x = x * 1103515245u + 12345u;
        px[i] = (uint16_t)((x >> 8) & 0xFFFFu);
    }
}

/* 16-bit pixels -> little-endian bytes, the layout the carrays and the GE
 * actually use (no host-endian assumption). */
static void pixels_to_le(const uint16_t *px, int n, uint8_t *out) {
    for (int i = 0; i < n; i++) {
        out[2 * i] = (uint8_t)(px[i] & 0xFF);
        out[2 * i + 1] = (uint8_t)(px[i] >> 8);
    }
}

static int hex_of(const uint8_t *buf, int n, char *out, size_t out_sz) {
    static const char *HEX = "0123456789abcdef";
    if ((size_t)(2 * n + 1) > out_sz)
        return 0;
    for (int i = 0; i < n; i++) {
        out[2 * i] = HEX[(buf[i] >> 4) & 15];
        out[2 * i + 1] = HEX[buf[i] & 15];
    }
    out[2 * n] = '\0';
    return 1;
}

static const char *find_repo_root(void) {
    static const char *CANDIDATES[] = {".", "..", "../..", "../../.."};
    static char probe[512];
    for (size_t i = 0; i < sizeof(CANDIDATES) / sizeof(CANDIDATES[0]); i++) {
        snprintf(probe, sizeof(probe), "%s/tools/build_textures.py", CANDIDATES[i]);
        FILE *fp = fopen(probe, "rb");
        if (fp != NULL) {
            fclose(fp);
            return CANDIDATES[i];
        }
    }
    return NULL;
}

/* Runs swizzle_ref.py: two hex lines, build_textures then convert_assets. */
static int python_reference(const char *root, int w, int h, char *bt, char *ca) {
    char cmd[1024];
    snprintf(cmd, sizeof(cmd), "python3 \"%s/tests/unit/swizzle_ref.py\" \"%s\" %d %d 2>/dev/null", root, root, w, h);
    FILE *p = popen(cmd, "r");
    if (p == NULL)
        return 0;
    int ok = fgets(bt, HEX_MAX, p) != NULL && fgets(ca, HEX_MAX, p) != NULL;
    int status = pclose(p);
    if (!ok || status != 0)
        return 0;
    bt[strcspn(bt, "\r\n")] = '\0';
    ca[strcspn(ca, "\r\n")] = '\0';
    return bt[0] != '\0' && ca[0] != '\0';
}

static int first_diff(const char *a, const char *b) {
    for (int i = 0; a[i] != '\0' && b[i] != '\0'; i++)
        if (a[i] != b[i])
            return i;
    return (a[0] == '\0' || b[0] == '\0') ? 0 : -1;
}

int main(void) {
    const char *root = find_repo_root();
    if (root == NULL) {
        fprintf(stderr, "FAIL: repo root not found — run this suite from tests/unit\n");
        return 1;
    }

    static uint16_t px[MAX_PIXELS];
    static uint8_t in[MAX_PIXELS * 2], out_fast[MAX_PIXELS * 2], out_16[MAX_PIXELS * 2];
    static char c_fast[HEX_MAX], c_16[HEX_MAX], py_bt[HEX_MAX], py_ca[HEX_MAX];
    int fails = 0, checks = 0;

    printf("C swizzle vs Python bakers (repo root '%s')\n", root);

    for (int s = 0; s < NSIZES; s++) {
        int w = SIZES[s].w, h = SIZES[s].h, n = w * h;
        gen_pixels(px, n);
        pixels_to_le(px, n, in);

        swizzle_fast(out_fast, in, (unsigned int)w * 2, (unsigned int)h);
        swizzle_fast_16bit(out_16, in, (unsigned int)w * 2, (unsigned int)h);
        if (!hex_of(out_fast, n * 2, c_fast, sizeof(c_fast)) || !hex_of(out_16, n * 2, c_16, sizeof(c_16))) {
            fprintf(stderr, "FAIL: hex buffer too small for %dx%d\n", w, h);
            return 1;
        }
        if (!python_reference(root, w, h, py_bt, py_ca)) {
            fprintf(stderr, "FAIL: python3/tests/unit/swizzle_ref.py produced no reference for %dx%d\n", w, h);
            fprintf(stderr, "  the swizzle reference needs python3 (the build's texture tools do too)\n");
            return 1;
        }

        checks += 3;
        if (strcmp(c_fast, c_16) != 0) {
            fprintf(stderr, "FAIL: %dx%d swizzle_fast != swizzle_fast_16bit (byte %d)\n", w, h, first_diff(c_fast, c_16));
            fails++;
        }
        if (strcmp(c_fast, py_bt) != 0) {
            fprintf(stderr, "FAIL: %dx%d C swizzle != tools/build_textures.py (byte %d)\n", w, h, first_diff(c_fast, py_bt));
            fails++;
        }
        if (strcmp(py_bt, py_ca) != 0) {
            fprintf(stderr, "FAIL: %dx%d tools/build_textures.py != tools/convert_assets.py (byte %d)\n", w, h,
                    first_diff(py_bt, py_ca));
            fails++;
        }
        printf("  %2dx%-3d %d pixels: %d byte-checks %s\n", w, h, n, 3, fails == 0 ? "match" : "MISMATCH");
    }

    if (fails > 0) {
        printf("FAILED: %d of %d swizzle parity checks failed\n", fails, checks);
        return 1;
    }
    printf("OK: swizzle parity — %d sizes x 3 checks, C == build_textures.py == convert_assets.py\n", NSIZES);
    return 0;
}
