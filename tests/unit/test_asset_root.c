/*
 * test_asset_root.c — GH #1331
 *
 * Pins the one asset root decision (src/asset_root.c): a bare relative name is
 * joined onto the root, anything already absolute is left alone, and a host
 * build (ASSET_ROOT == "") never prefixes. If someone re-introduces a second
 * search root, or lets "ms0:/..." get rewritten, this fails.
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "asset_root.h"

static int failures = 0;

static void expect(int cond, const char *what) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", what);
        failures++;
    }
}

static void expect_path(const char *root, const char *name, int want, const char *want_out, const char *what) {
    char out[256];
    memset(out, 0, sizeof(out));
    int got = asset_root_path(root, name, out, sizeof(out));
    if (got != want || (want == 1 && strcmp(out, want_out) != 0)) {
        fprintf(stderr, "FAIL: %s — got %d '%s', want %d '%s'\n", what, got, out, want, want_out);
        failures++;
    }
}

static void expect_join(const char *root, const char *name, int want, const char *want_out,
                        const char *what) {
    char out[256];
    memset(out, 0, sizeof(out));
    int got = asset_root_join(root, name, out, sizeof(out));
    if (got != want || (want == 1 && strcmp(out, want_out) != 0)) {
        fprintf(stderr, "FAIL: %s — got %d '%s', want %d '%s'\n", what, got, out, want, want_out);
        failures++;
    }
}

int main(void) {
    // A bare relative name is joined onto the root.
    expect_join("/game", "tiles.png", 1, "/game/tiles.png", "bare name joins root");
    expect_join("ms0:/PSP/GAME/PSPalatro", "ui/sidebar.png", 1,
                "ms0:/PSP/GAME/PSPalatro/ui/sidebar.png", "subdir name joins root");
    expect_join("/game/", "tiles.png", 1, "/game/tiles.png", "trailing slash not doubled");
    expect_join("/game///", "t.png", 1, "/game/t.png", "all trailing slashes collapsed");

    // Nothing to try: an empty root (host build), an empty name, or absolute.
    expect_join("", "tiles.png", 0, "", "empty root (host) never prefixes");
    expect_join("/game", "", 0, "", "empty name");
    expect_join("/game", "/abs/tiles.png", 0, "", "POSIX-absolute left alone");
    expect_join("/game", "ms0:/PSP/GAME/x.png", 0, "", "ms0: path left alone");

    // A result that does not fit is refused, not truncated.
    {
        char small[12];
        int got = asset_root_join("/game", "very_long_texture_name.png", small, sizeof(small));
        expect(got == 0, "oversized result refused");
    }
    {
        char tiny[1];
        expect(asset_root_join("/game", "t.png", tiny, sizeof(tiny)) == 0, "1-byte buffer refused");
    }

    // Defensive: NULLs must not crash.
    expect(asset_root_join(NULL, "t.png", NULL, 0) == 0, "NULL arguments refused");

    // #2679: a file the game writes (the debug log) lands under the same root,
    // so it follows the deployed folder the build was told about. An empty root
    // is the host case and keeps the bare name.
    expect_path("ms0:/PSP/GAME/PSGame", "debug_v4096.log", 1, "ms0:/PSP/GAME/PSGame/debug_v4096.log",
                "log path follows the deploy folder");
    expect_path("ms0:/PSP/GAME/PSGame/", "debug_v4096.log", 1, "ms0:/PSP/GAME/PSGame/debug_v4096.log",
                "log path does not double the slash");
    expect_path("", "debug_v4096.log", 1, "debug_v4096.log", "host log stays beside the working directory");
    expect_path("ms0:/PSP/GAME/PSGame", "ms0:/PSP/GAME/Other/x.log", 1, "ms0:/PSP/GAME/Other/x.log",
                "an absolute write path is left alone");
    {
        char small[12];
        expect(asset_root_path("ms0:/PSP/GAME/PSGame", "debug_v4096.log", small, sizeof(small)) == 0,
               "an oversized log path is refused, not truncated");
    }
    {
        char out[32];
        expect(asset_root_path(NULL, "debug.log", out, sizeof(out)) == 1 && strcmp(out, "debug.log") == 0,
               "a NULL root is the host case");
    }
    expect(asset_root_path("/game", "debug.log", NULL, 0) == 0, "NULL output refused");

    // Host build contract: ASSET_ROOT is compiled in empty, so the loader has
    // no fallback and resolves relative to the working directory.
    {
        char out[256];
        expect(ASSET_ROOT[0] == '\0', "host build has an empty ASSET_ROOT");
        expect(asset_root_candidate("tiles.png", out, sizeof(out)) == 0,
               "candidate is a no-op on the host");
    }

    if (failures != 0) {
        fprintf(stderr, "test_asset_root: %d check(s) failed\n", failures);
        return 1;
    }
    printf("OK: asset root — join/absolute/empty-root/overflow/path cases (20 checks)\n");
    return 0;
}
