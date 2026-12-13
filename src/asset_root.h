#pragma once

#include <stddef.h>

// ============================================================================
//  asset_root.h - the one asset root (GH #1331)
//
//  The game reads assets from exactly one root, and it is stated exactly once:
//
//    * the Makefile deploys into $(ASSETS_DST) == $(PSP_GAME_DIR), the game
//      directory next to EBOOT.PBP, and compiles the same value in with
//      -DASSET_ROOT="ms0:/PSP/GAME/$(PSP_BASE)";
//    * the loader (src/graphics.c) tries the path as given - absolute, or
//      relative to the working directory, which is the game directory on PSP -
//      and then this root, once, before reporting the miss by name.
//
//  Host builds leave ASSET_ROOT empty and resolve relative to the working
//  directory (the repository root), so host tests and tools are unaffected.
//
//  Assets are never read from, nor written to, ms0:/PSP/SAVEDATA/...: that
//  directory is player data (src/save.h).
// ============================================================================

#ifndef ASSET_ROOT
#define ASSET_ROOT ""
#endif

// Pure path decision, pinned by tests/unit/test_asset_root.c:
//
//   asset_root_join("/game", "tiles.png",  out, n) -> 1, out = "/game/tiles.png"
//   asset_root_join("",      "tiles.png",  out, n) -> 0   (host: nothing to try)
//   asset_root_join("/game", "ms0:/x.png", out, n) -> 0   (already absolute)
//   asset_root_join("/game/", "tiles.png", out, n) -> 1   (slash not doubled)
//
// A result that would not fit `out` is refused (returns 0) rather than
// silently truncated.
int asset_root_join(const char *root, const char *name, char *out, size_t out_sz);

// asset_root_join(ASSET_ROOT, ...) - the loader's single fallback.
int asset_root_candidate(const char *name, char *out, size_t out_sz);

// Where a file the game WRITES (the debug log) lives, for a caller holding a
// root. Same join as asset_root_join when the root is non-empty, but an empty
// root is not a refusal: a host build writes the bare name beside its working
// directory. An already-absolute name is copied unchanged. Refuses (returns 0)
// a name that would not fit, rather than truncating it. Pinned by
// tests/unit/test_asset_root.c.
//
//   asset_root_path("/game", "debug.log", out, n)          -> 1, "/game/debug.log"
//   asset_root_path("",      "debug.log", out, n)          -> 1, "debug.log"
//   asset_root_path("/game", "ms0:/x.log", out, n)         -> 1, "ms0:/x.log"
int asset_root_path(const char *root, const char *name, char *out, size_t out_sz);
