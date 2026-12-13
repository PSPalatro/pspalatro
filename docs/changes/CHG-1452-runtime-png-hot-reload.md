---
type: change
status: archived
area: project
tags: [chg, runtime,png,hot,reload]
created: |
---

# CHG-1452-runtime-png-hot-reload

| Field | Value |
|-------|-------|
| Created | 2026-09-14 |
| Last updated | 2026-09-15 |
| Owner | build agent |

## Context

A runtime PNG hot-reload (SELECT+START re-reads deployed PNGs without restarting PPSSPP) was written and committed locally as `bd7bf706` — but it reached no branch:` main` never had it, and its `src/asset.h` hunk collided with #1330. Rescued to `rescue/runtime-png-hot-reload` (`e1ce3c51`) so the work survived; #1452 lands it.

Landing it is not a rebase, because the feature was written against a convention #1330 deleted. `d2f662e5 fix(#1330): delete the dead asset cache layer, add one memoisation point` replaced the ad-hoc plain-`int` sentinel guards (`-2` = uninitialised, `-1` = failed) with `struct LazyTex {handle, attempted}` plus `lazy_tex_reset()` — and those two sentinel cases *are* what the reload primitive's special-case branches handled. The same commit deleted `src/asset.h`, which is where the feature declared `asset_reload_png()`: a prototype that is never defined and never called, so the cherry-pick's modify/delete conflict resolved by accepting the deletion. Two of the feature's own docs described that phantom wrapper as the programmatic reload entry point, and listed a `BlindChips` lazy slot that #1330 had already removed.

## Approach

Cherry-pick both rescued commits, then split the reload surface along the two conventions that now coexist rather than forcing one shape onto both:

- `graphics_reload_runtime_png(png_name, int *handle_ptr)` — unchanged in role, for the eagerly-loaded plain-`int` arrays (`g_tex_handles[TEX_*]`, `g_shop_tex[]`, `g_shop_bg_tex[]`). Its `-2` branch is deleted, not ported: nothing passes `-2` any more (`grep -rn '\-2' src` finds only `graphics_set_texture`'s framebuffer-as-texture sentinel, an unrelated domain).
- `graphics_reload_lazy_tex(struct LazyTex *)` — new, for the memoised slots (`s_editions_tex`, `g_crt_overlay_tex`). The memo owns the handle, so the reload must go through it: free the slot the memo holds, then `lazy_tex_reset()` and let the owning loader re-read the PNG on its next use. Going around the memo (destroy + `graphics_load_texture_from_png_file`) would have flattened editions.png to the generic 16-bit path and dropped its `ASSET_ROOT` fallback.
- Call sites follow the split: `ui_builders_reload_lazy_runtime_pngs()` loses its `s_blind_chips_tex` line (#1330 left one decode at `g_tex_handles[TEX_BLIND_CHIPS]`, already reloaded by the draw_core helper) and reloads editions through the lazy primitive; `draw_core`'s CRT overlay likewise.
- One defect fixed while landing: `int g_shop_bg_tex[SHOPTEX_COUNT];` had no initialiser, so every entry was `0` — a *valid* slot index — until `shop_tex_init()` ran. A SELECT+START before the shop had ever drawn would have destroyed whatever occupied slot 0. It now initialises to `-1` like the `g_shop_tex` array beside it.
- Docs corrected to what the code does: phantom wrapper removed from `RUNTIME_PNG_RELOAD.md` and `WORKFLOWS.md`, the sidebar count fixed (16, not 18 — verified against `sidebar.h`), and the retry semantics stated — the press drops the memo, so a lazy texture whose first load failed *is* retried, while outside that press the failure stays cached for the session.
- The card-render visual test (`tests/visual/test_card_render/`) unifies `graphics.c` into its blob, so the new dispatcher's calls had nothing to bind to: it now includes `src/lazy_tex.c` — as every host-unit target already links it — and carries no-op stubs for the three per-TU fan-outs, next to the stubs that file already keeps for the same reason. The reload is input-triggered and that test has no input path.

Deliberately not landed: the rescue's second commit `e1ce3c51` is a `.gitignore` line for `src/generated/` — unrelated housekeeping, and `src/generated/` is a retired path in this repo (`scripts/check-context.sh` fails a doc that points at it; nothing is tracked there on `main`). Bundling it would re-list a dead path on a lane that should stay surgical. If the texture pipeline wants it, it belongs to that pipeline's lane.

## Tasks

- [x] Cherry-pick `bd7bf706` + `e1ce3c51`; resolve the `src/asset.h` modify/delete conflict
- [x] Add `graphics_reload_lazy_tex()` and re-point the two memoised call sites
- [x] Drop the retired `-2` sentinel branch
- [x] Fix the uninitialised `g_shop_bg_tex[]`
- [x] Correct the docs (phantom wrapper, sidebar count, retry semantics)
- [x] Fix the card-render visual test's link (it unifies `graphics.c` but not the three fan-out targets)
- [x] Local gates green (`check-chg-record.sh`, `pre-merge-check.sh`)
- [x] PR #1457 — CI green, which is the acceptance test for the linked build

## Verification

Measured 2026-09-14/15 in worktree `<local>/PSP-latro-1-1452-png-hot-reload`, branch `issue/1452-png-hot-reload` (cut off `github/main b1d5c66d`, rebased onto `b0c786b0`):

| Check | Result |
|---|---|
| Cherry-pick `bd7bf706` | CONFLICT (modify/delete) on `src/asset.h` only; resolved by accepting the deletion |
| Cherry-pick `e1ce3c51` | applies clean; excluded from this lane by decision (above) |
| Lane diff vs `main` (`b0c786b0`) | 14 files, +456 / −8 (source, docs, CHG, visual test) |
| Rebased twice as `main` moved under the lane: `b11805b3` (#1450) then `b0c786b0` (#1455/#1456) | each round the only conflict was `docs/changes/INDEX.md`; resolved keeping every row (1450, 1455, 1452) |
| PSP build — `make` | exit 0, zero errors, zero warnings |
| Link — `psp-nm pspalatro.elf` | `graphics_reload_lazy_tex` `T 0883c108`, `reload_runtime_png_internal` `t 0884d514`, `lazy_tex_reset` `T 088a0214`, `lazy_tex_get`, `lazy_once` all defined; the three per-TU helpers present |
| Card-render visual test — `make test-visual` | first run failed to link: 3 undefined per-TU fan-outs + `lazy_tex_reset`. Fixed in `tests/visual/test_card_render/` (include the real `lazy_tex.c`, as every host target does; stub the three fan-outs this test has no input path for); now exit 0 (25 s) |
| Sidebar count corrected to 16 | verified against `src/ui/sidebar.h:26` (`SIDEBAR_TEX_COUNT // number of sidebar textures (16)`) and the 16 entries of `g_shop_tex_names[]` — the document's "18" was wrong |
| Host unit build — `make -C tests/unit` | exit 0 after touching all six edited sources (they recompile; no new warnings from any of them) |
| Host unit suite — `make -C tests/unit run` | "All suites passed" (35 s), including `test_lazy_tex` — the memo API the new primitive drives |
| Formatting — `git clang-format --staged` (22.1.8, the CI pin) | applied the feature's own violations in `src/game_loop.c`, `src/graphics.c` and the visual test; re-run reports "did not modify any files" |
| Change record — `scripts/check-chg-record.sh` | PASS (record `CHG-1452-runtime-png-hot-reload.md`, id 1452, unique on `main`) |
| Repo gates — `scripts/pre-merge-check.sh` with `PSP_LATRO_SKIP_CPPCHECK=1` | exit 0, "All pre-merge checks passed — ready to merge into main" (135 s): `make test` PASS, `make test-visual` PASS, memory budget 13,407 KB free vs 11,776 KB required |
| PR #1457 CI | 7/7 green on `0414912f`: Code Style, Semgrep Rules, PSP Build (native), Unit Tests (Host), Asset Constraints, "All checks passed"; the PPSSPP boot smoke reports SKIPPED without an emulator |

- The reload primitive itself has no host test: it lives in `src/graphics.c`, which needs the PSP GU/stb paths and is not part of the host unit set. It is verified here by compiling, linking, and symbol presence; the memo API underneath it has the `test_lazy_tex` suite. Stated plainly rather than implied by the green suite above.
- CI is the acceptance test: the local gate skips `cppcheck` (`PSP_LATRO_SKIP_CPPCHECK=1`, a 20-minute local tax) and CI runs it, along with the Code Style job whose base is now the merge base (#1448).

## Context sync

- [x] Yes — updated:
  - [x] `docs/project/CONTEXT.md` (registers `docs/project/RUNTIME_PNG_RELOAD.md` in the doc index)
  - [x] `docs/project/WORKFLOWS.md` (the reload surface and the two primitives)
  - [x] Ran `bash scripts/check-context.sh` — passed; no current doc points at the retired `src/generated/`

## Notes

- The trigger is a hold-edge, not a toggle: SELECT+START must be held last frame and now. Documented, since a fast tap silently does nothing.
- A lazy load that failed (missing or misnamed PNG) is retried on the next press because the memo is dropped; between presses the failure stays cached (#1330), so there is no per-frame re-decode.
- Environment caveat, not investigated: the first `make test` in this worktree never returned (~33 min, session aborted). The same two steps run serially and green (build 10 s, suite 35 s), and the gate's own `make test` step passed on the same tree (135 s end to end), so nothing here points at this change — but the parallel `-j$(sysctl -n hw.ncpu)` build step is the suspect and the cause is unidentified.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
