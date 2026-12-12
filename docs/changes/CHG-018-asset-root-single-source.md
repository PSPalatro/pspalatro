---
type: change
status: archived
area: project
tags: [chg, asset,root,single,source]
created: |
---

# CHG-018-asset-root-single-source

| Field | Value |
|-------|-------|
| Created | 2026-09-10 |
| Last updated | 2026-09-10 |
| Owner | build agent |

## Context

GH #1331 (milestone v1.7), one of the children of the UI/asset-pipeline audit
(`docs/audit/UI-ASSET-PIPELINE-2026-09-10.md`, findings L12/L19/L20). The issue's four
acceptance criteria:

1. one asset root, stated once, used by **both** the Makefile and the loader;
2. assets are **not** deployed into the save directory;
3. the probe ladder is deleted — a miss is a clear, named failure;
4. a test pins the C swizzle to the Python swizzle so the two bakers cannot drift.

Re-verified against mainline (`df86138e`) before touching anything:

- `graphics_load_image` probed **five** paths per file (`src/graphics.c:429-446`): the
  name as given, `ms0:/PSP/SAVEDATA/PSPALATRO/`, `ms0:/SAVEDATA/PSPALATRO/`,
  `ms0:/PSP/`, `ms0:/`.
- The font loader carried its **own** ladder, hardcoding `ms0:/PSP/GAME/PSPalatro/`
  (`src/graphics.c:218`, `:255`) — a path it could not know, since the deploy directory
  carries a per-worktree suffix.
- `draw_core.c:357-361` hand-rolled a **third** attempt at the same idea for
  `BlindChips.png`, on top of the loader's ladder.
- `make deploy-ppsspp` wrote the runtime PNGs into `SAVEDATA/PSPALATRO`
  (`Makefile` `ASSETS_DST`) — the same directory as `save.dat` (`src/save.h`).
- `docs/ARCHITECTURE.md:571` described the filesystem origin as the **game dir**;
  `docs/ASSETS.md:27` described the **save dir**. Both were "documented"; the deploy
  agreed with one of them. Nothing could be validated because there was no agreed
  invariant — the finding that opened this issue.
- The swizzle existed in **four** copies — `src/graphics.c` (`swizzle_fast` and
  `swizzle_fast_16bit`, byte-identical bodies; the `_16bit` variant is just the same
  16-bytes-per-row-step mover called with a byte width) plus one copy each in
  `tools/build_textures.py` and `tools/convert_assets.py` — with **no** test tying them
  together. A change to either baker would ship art the runtime reads transposed.

## Changes

**The root, stated once**

- **New `src/asset_root.h`.** `ASSET_ROOT` is the one asset root: the game directory
  next to `EBOOT.PBP`. The Makefile compiles in the same value it deploys to
  (`PSP_BASE` → `ASSET_ROOT_PSP`, passed as `-DASSET_ROOT=…`), so the deploy and the
  loader cannot disagree. Host builds (`HOST_TEST`) define no root and read from the
  repo working directory, unchanged.
- **New `src/asset_root.c`** holds the decision as a pure, host-testable function:
  `asset_root_join(root, name, out, n)` joins a bare relative name onto a root and refuses
  everything else - an empty root (host), an empty name, a POSIX-absolute or `ms0:` path,
  and a result that would not fit `out` (refused, not truncated). A trailing slash on the
  root is collapsed, so `ASSET_ROOT` with or without one is safe. `asset_root_candidate()`
  is the `ASSET_ROOT`-flavoured wrapper the loader calls. Dependency-free (no PSP headers)
  for the same reason `src/swizzle.c` is.
- **New `tests/unit/test_asset_root.c`** (13 checks) pins that behaviour and the host
  contract (`ASSET_ROOT` empty => the candidate is a no-op), so re-introducing a second
  search root, or letting an absolute path be rewritten, fails `make test`.

**Deploy — out of player data**

- `Makefile`: `ASSETS_DST = $(PSP_GAME_DIR)` (recursive `=`, so it resolves after
  `PSP_GAME_DIR` is defined, the same way `deploy` overrides `PSP_DIR`).
- `deploy-assets` purges stale asset PNGs from the pre-#1331 save-dir target
  (`LEGACY_ASSETS_DST`), and reports how many. It only ever removes `*.png` it previously
  put there — never `save.dat`, `highscores.dat`, `collection.dat`, `settings.ini`.
- Running the deploy on this machine found the save dir also holding **48 retired content
  files** - 40 `.tex` (the pre-atlas texture format), 6 `.fnt` fonts and an `EBOOT.PBP`,
  all predating the move. Nothing in the repo writes any of them today. `deploy-assets`
  now *reports* them rather than silently deleting, and the opt-in
  `make purge-save-dir-assets` lists every file it removes. The globs cannot match
  `save.dat` / `highscores.dat` / `collection.dat` / `profile1.dat` / `settings.ini` -
  after the purge the save dir held exactly those 6 player-data files.

**Loader — two attempts, named failure**

- `src/graphics.c`: `asset_root_candidate()` / `asset_miss_report()` replace the ladder.
  `graphics_load_image` tries the path as given (absolute, or relative to the working
  directory), then the same name under `ASSET_ROOT`, then reports
  `asset_miss (image): '<file>' …` to `debug.log` via `debug_log_event` and stderr. The
  three `SAVEDATA`/`ms0:` guesses are gone.
- The same two attempts now serve the font loader (`.fnt` and its atlas), replacing its
  hardcoded game-dir guess; the font atlas routes through `graphics_load_image` so there
  is one chokepoint.
- `graphics_load_image` also zeroes the returned `struct Image`. It previously returned
  `w`/`h`/`channels` **uninitialised** on failure — callers only checked `.data`, so it
  never bit, but the struct is now safe to inspect on the miss path.
- `src/draw_core.c`: the `BlindChips.png` three-try block collapses to one call.

**Swizzle — one implementation, pinned**

- **New `src/swizzle.{h,c}`**: `swizzle_fast` / `swizzle_fast_16bit` moved out of
  `graphics.c`. The moved bodies are byte-identical to the originals (checked by diff,
  not by eye), so this is a move, not a rewrite. The extraction exists so the host test
  can link **the code the game runs** rather than a copy of it.
- `src/main.c`: unity TU now includes `swizzle.c` (the dev/per-file build picks it up via
  `UNITY_SRC`; the dev generator strips the include as it does for every other TU).
- The `-Wmaybe-uninitialized` pragma around the movers is now gcc-only; clang was warning
  about the unknown warning group on every host test build.
- **New `tests/unit/test_swizzle_parity.c`** + `tests/unit/swizzle_ref.py`: for five
  sizes (8×8, 16×16, 32×8, 8×32, 64×16) a deterministic buffer is swizzled four ways —
  `swizzle_fast`, `swizzle_fast_16bit`, `tools/build_textures.py:swizzle`,
  `tools/convert_assets.py:swizzle` — and all four byte sequences must match (3 checks ×
  5 sizes = 15). The Python side executes the committed tool sources; if PIL is
  unavailable the helper falls back to loading the `swizzle` function out of the same
  file, so the pin holds either way. Registered above `TEST_TARGETS` (parse-time
  expansion — the #1325 lesson).

**Docs — one story**

- `docs/ARCHITECTURE.md` §15: origin 2 is the game dir via `graphics_load_image`; the
  "origins 2 and 4 are the same directory" note becomes the #1331 statement of the single
  root plus the purge.
- `docs/ASSETS.md`: deploy target, the one-root paragraph, the retired-name table row for
  `assets/textures/`, and the swizzle row (four copies, pinned by the new test).
- `docs/texture-mapping.md`: six places that named `SAVEDATA/PSPALATRO` as the runtime
  asset location (§4.1, §4.7 heading + body, §5 step 11, and the two summary rows).
- `.opencode/skills/psp-save-load/SKILL.md`: the claim that `graphics.c` "reuses the same
  `SAVEDATA/PSPALATRO/` path as a fallback asset location" is now false and says so.

## Verification

All commands run in the `issue/1331-asset-root` worktree; raw logs in the PR.

| Check | Result |
|---|---|
| `make test` (host, full suite) | **exit 0, "All suites passed"**, with both new tests in the suite |
| `test_swizzle_parity` | 5 sizes x 3 checks = 15, C == `build_textures.py` == `convert_assets.py` |
| Parity test can fail | planted `blockx * 8` -> `blockx * 4` in `tools/convert_assets.py`: 3 of 15 checks FAIL, exit 1; restored (`git diff` empty). 8x8 still passes - with one 8-pixel block that drift is unreachable, which is why the larger sizes are in the list. |
| `test_asset_root` | **13 checks PASS**; failable: deleting the `ms0:` guard makes `asset_root_join("/game", "ms0:/PSP/GAME/x.png", ...)` return 1 and the test FAILs, exit 1, file restored |
| Swizzle move is a move | moved 65-line block diffed against the original: identical |
| Root is compiled in | `strings EBOOT.PBP \| grep -c 'PSPalatro-PSP-latro-1-asset-root-1331'` = 1, i.e. the compiled `ASSET_ROOT` is the same `PSP_BASE` the deploy used |
| Ladder is gone from the binary | `strings` finds the `ASSET_ROOT` string and **zero** `SAVEDATA` asset paths |
| Deploy layout | game dir: 63 files (56 PNGs + `EBOOT.PBP` + the 6 referenced fonts); save dir: 0 PNGs, then 0 retired content files after the purge |
| PSP build + boot (PPSSPP 1.20.4) | banner `pspalatro_v0.14.2-531-gdf86138e`, built 21:50 from this worktree; boot steps `archive_open`, `game_init_draw`, `boot_textures`, `tile_load (preload)` all `ok:true`; **0 `asset_miss` events**; ~1.6k frames rendered |
| Miss is a named failure (hardware) | stashed `font_6x11.png` + `font_6x11.fnt` out of the game dir and rebooted: 2 `asset_miss` events, `{"e":"asset_miss","kind":"font","file":"font_6x11.fnt","root":"ms0:/PSP/GAME/PSPalatro-PSP-latro-1-asset-root-1331"}` (the two font roles that use 6x11), boot still completes, no crash. Files restored, rebooted: 0 misses |
| `scripts/check-context.sh` | exit 0 in 4.7s, 4/4 checks (`#1324`'s check still green over the edits) |
| `make verify-assets` | 46 carrays + `tex_manifest.c/h` byte-identical; 99 files, 0 violations |

## Deliberately not done

- **Two more hardcoded game-dir paths, same defect class, left alone**: the EBOOT still
  carries `ms0:/PSP/GAME/PSPalatro/debug.log` (`src/main.c:349`) and
  `ms0:/PSP/GAME/PSPalatro/screen.tga` - the *plain* directory, without the per-worktree
  suffix, so every worktree build has been writing its log and screenshots into another
  build's directory. Fixing them means deciding whether per-build logs are wanted (several
  sessions read `debug.log`), which is a workflow call, not a path bug. Verified by
  `strings`; no tooling in the repo harvests those paths by name.

- **`archive.c`'s seven-path ladder is kept** (`src/archive.c:15-23`: `ms0:/PSP/game.love`,
  `ms0:/game.love`, `ms0:/PSP/Balatro.exe`, …). It looks like the same disease but is a
  different lifecycle: it hunts for the **upstream pack the user places by hand** — a file
  the project never deploys, whose name varies by how the user obtained it. It is the
  archive origin (origin 3 in §15), not the filesystem asset root. Rewriting it trades a
  boot-path risk for no acceptance gain. Named here so the next reader does not mistake it
  for an oversight.
- **`src/save.c:24` re-declares `SAVE_PATH`** alongside `src/save.h:22`. Two definitions of
  the save directory is the same defect class, one directory over; it belongs with the
  save-isolation work (#1302/#1316), not in the asset-root change. Noted, not touched.
- The audit doc's own L12 row still reads "the deploy half … still stands on both lines".
  That file is a dated snapshot (`docs/audit/UI-ASSET-PIPELINE-2026-09-10.md`); this CHG is
  the record that the deploy half no longer stands.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
