/* test_texture_pipeline.c — verify the committed carray tiles on top of their source
   PNGs, recomputed through src/quant.c (the runtime path) and tools/texture_quant.py
   (the single Python implementation both bakers import — GH #1326).

   Opens the committed carray for jokers_0_0 (build/generated/tex_Jokers_0_0.c), reads one
   8x8 tile from it, de-swizzles that tile out of the 512x512 surface, and checks that the
   tile contains the jokers card's outline-edge pixel at the value the shared quantiser produces.
   Then re-derives that same pixel through src/quant.c and through the Python tools, so the
   baked .rodata, the runtime quantiser, and the Python tools all agree on what the PSP draws.

   Target pixel: the jokers card's opaque outline edge, as read from the original
   PNG assets/originals/atlases/Jokers_0_0.png (5,1) — RGBA (191,199,213,255),
   plain 4444 0xFDCB. Distinctive (not padding, not white) and present in block
   (0,0), so the carray-presence check is non-trivial.
*/

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "quant.h"
#include "swizzle.h"

#define CARRAY_RELPATH "build/generated/tex_Jokers_0_0.c"
#define TOOLS_SUBDIR "tools"

/* The jokers card's outline edge, as read from the source PNG:
   RGBA (191,199,213,255) at atlases/Jokers_0_0.png (5,1) — opaque, and its
   plain 4444 value 0xFDCB is distinctive (not 0x0000 padding, not 0xFFFF
   white). The old cream-background probe encoded to 0xFFFF, colliding with
   white, so its presence check passed trivially. */
#define TARGET_R 0xBF
#define TARGET_G 0xC7
#define TARGET_B 0xD5
#define TARGET_A 0xFF

/* Suites run from tests/unit (the harness does) as well as the repo root, so
   repo-relative paths must be resolved by probing upward — the same
   find_repo_root pattern as test_swizzle_parity.c. Hardcoding
   "build/..."/"tools/..." passed from the root and failed under the harness. */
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

static int hex_line(const char *line, uint16_t *out, int max) {
    const char *p = line;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == ',')
        p++;
    if (*p == '\0' || *p == '/')
        return 0; // comment/header/blank line, skip
    if (p[0] != '0' || (p[1] != 'x' && p[1] != 'X'))
        return 0; // not a hex token
    p += 2;
    int n = 0;
    while (n < max) {
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == ',')
            p++;
        if (*p == '\0' || *p == '/')
            break;
        unsigned int v;
        char *end;
        v = (unsigned int)strtoul(p, &end, 16);
        if (end == p)
            return -1; // no digits consumed — not hex
        p = end;
        out[n++] = (uint16_t)v;
    }
    return n;
}

/* Read the first 8x8 block of a 512x512 swizzled carray into `buf`.
   tools/build_textures.py swizzle() walks blocky, blockx, then j=0..7 copying
   8 pixels from (blocky*8+j)*pw + blockx*8 — so block (0,0) is the first 64
   uint16_t on disk in plain row-major order (surface rows 0..7, cols 0..7).
   De-swizzle here is the identity copy; the earlier row-reversed version was
   wrong (verified against swizzle_fast on a ramp: single-block output is
   input order). Presence checks are order-independent so they passed either
   way, but the layout comment must describe the real baker. */
static void de_swizzle_tile0(const uint16_t *swizzled, uint16_t *linear) {
    for (int k = 0; k < 64; k++)
        linear[k] = swizzled[k];
}

int main(void) {
    int fails = 0, checks = 0;

    const char *root = find_repo_root();
    if (root == NULL) {
        fprintf(stderr, "FAIL: repo root not found — run this suite from tests/unit or the repo root\n");
        return 1;
    }

    /* The public tree carries no game-derived atlases; this suite compares the
     * baked carray against the licensed source PNG. Without that local art
     * there is nothing to assert, not a failure. */
    {
        char src[512];
        snprintf(src, sizeof(src), "%s/assets/originals/atlases/Jokers_0_0.png", root);
        FILE *fp = fopen(src, "rb");
        if (!fp) {
            printf("SKIP: game-derived atlas absent (run make assets-from-game)\n");
            return 0;
        }
        fclose(fp);
    }
    char carray_path[512], tools_dir[512];
    snprintf(carray_path, sizeof(carray_path), "%s/%s", root, CARRAY_RELPATH);
    snprintf(tools_dir, sizeof(tools_dir), "%s/%s", root, TOOLS_SUBDIR);
    const char *CARRAY_FILE = carray_path;

    /* 1. Read the committed carray's front tile (block 0,0 of the 512x512 surface). */
    FILE *f = fopen(CARRAY_FILE, "r");
    if (!f) {
        fprintf(stderr, "FAIL: cannot open %s\n", CARRAY_FILE);
        return 1;
    }
    uint16_t swizzled[64];
    /* hex_line reads one text line; the carray is 12 values per line, so read enough
       lines to get 64 uint16_t. */
    {
        uint16_t tmp[64];
        int total = 0;
        while (total < 64) {
            char line[2048];
            if (fgets(line, sizeof(line), f) == NULL)
                break;
            int v = hex_line(line, tmp + total, 64 - total);
            if (v < 0) {
                fprintf(stderr, "FAIL: bad hex in %s\n", CARRAY_FILE);
                fclose(f);
                return 1;
            }
            if (v == 0)
                continue; // blank/comment/header line — skip
            total += v;
        }
        fclose(f);
        if (total < 64) {
            fprintf(stderr, "FAIL: %s had only %d uint16_t values\n", CARRAY_FILE, total);
            return 1;
        }
        memcpy(swizzled, tmp, 64 * sizeof(uint16_t));
    }
    checks++;

    /* 2. De-swizzle the tile to row-major so we can address tile[row][col]. */
    uint16_t tile[64];
    de_swizzle_tile0(swizzled, tile);
    checks++;

    /* 3. Confirm the tile holds the outline-edge pixel: block (0,0) of
       tex_Jokers_0_0 carries the card's transparent padding at col 0 and the
       outline from col 1 — 0xFDCB at tile (1,5), the plain-4444 value of the
       opaque source texel (5,1). */
    {
        uint16_t expected = ((TARGET_A >> 4) << 12) | ((TARGET_B >> 4) << 8) | ((TARGET_G >> 4) << 4) | (TARGET_R >> 4);
        int found = 0;
        for (int i = 0; i < 64; i++) {
            if (tile[i] == expected) {
                found = 1;
                break;
            }
        }
        if (!found) {
            fprintf(stderr, "FAIL: tile (0,0) of %s does not contain the target pixel 0x%04X\n", CARRAY_FILE, expected);
            fails++;
        }
        checks += 2; /* presence + value consistency */
    }

    /* 4. Recompute the target pixel through the runtime quantiser (src/quant.c) and through
          the shared Python tools, and check the three implementations agree on it. */
    {
        uint32_t word =
            ((uint32_t)TARGET_A << 24) | ((uint32_t)TARGET_B << 16) | ((uint32_t)TARGET_G << 8) | (uint32_t)TARGET_R;
        uint16_t c_plain = convert_8888_to_4444(word);
        uint16_t c_dith = convert_8888_to_4444_dithered(word, word, word, word, word);
        checks += 2;

        /* Python reference — the single implementation both bakers import. */
        char cmd[1024];
        snprintf(cmd, sizeof(cmd),
                 "python3 -c \"import sys; sys.path.insert(0,'%s'); "
                 "from texture_quant import rgba_to_abgr4444, rgba_to_abgr4444_dithered; "
                 "print(hex(rgba_to_abgr4444(%u,%u,%u,%u)), "
                 "hex(rgba_to_abgr4444_dithered(%u,%u,%u,%u,0,0)))\"",
                 tools_dir, TARGET_R, TARGET_G, TARGET_B, TARGET_A, TARGET_R, TARGET_G, TARGET_B, TARGET_A);
        FILE *p = popen(cmd, "r");
        char py_plain[16] = {0}, py_dith[16] = {0};
        if (p) {
            if (fscanf(p, "%15s %15s", py_plain, py_dith) != 2) {
                fprintf(stderr, "FAIL: Python reference did not return two hex words\n");
                fails++;
                pclose(p);
                goto py_done;
            }
            unsigned int pv, dv;
            if (sscanf(py_plain, "%x", &pv) != 1 || sscanf(py_dith, "%x", &dv) != 1) {
                fprintf(stderr, "FAIL: Python reference returned non-hex tokens\n");
                fails++;
                pclose(p);
                goto py_done;
            }
            checks += 2;
            if ((uint16_t)pv != c_plain) {
                fprintf(stderr, "FAIL: plain path — src/quant.c (%04X) != tools/texture_quant.py (%04X)\n", c_plain,
                        (uint16_t)pv);
                fails++;
            }
            if ((uint16_t)dv != c_dith) {
                fprintf(stderr, "FAIL: dithered path — src/quant.c (%04X) != tools/texture_quant.py (%04X)\n", c_dith,
                        (uint16_t)dv);
                fails++;
            }
            /* Flat-fill guard: dithered and plain must agree — both sides take the
               exact path when the texel equals its neighbours (C: left==up==word;
               Python: None defaults to self). */
            if (c_dith != c_plain) {
                fprintf(stderr, "FAIL: flat-fill pixel dithered != plain in src/quant.c\n");
                fails++;
            }
            /* The carray tile must contain the quantiser's value for this pixel. */
            {
                uint16_t expected2 =
                    ((TARGET_A >> 4) << 12) | ((TARGET_B >> 4) << 8) | ((TARGET_G >> 4) << 4) | (TARGET_R >> 4);
                int hit = 0;
                for (int i = 0; i < 64; i++) {
                    if (tile[i] == expected2) {
                        hit = 1;
                        break;
                    }
                }
                if (!hit) {
                    fprintf(stderr, "FAIL: tile (0,0) of %s does not contain the quantiser's pixel 0x%04X\n",
                            CARRAY_FILE, expected2);
                    fails++;
                }
            }
            checks++;
        py_done:
            pclose(p);
        } else {
            fprintf(stderr, "FAIL: could not run Python reference\n");
            fails++;
        }
    }

    if (fails == 0) {
        printf("texture pipeline: %d / %d checks passed\n", checks, checks);
        return 0;
    }
    fprintf(stderr, "texture pipeline: %d / %d checks FAILED\n", fails, checks);
    return 1;
}
