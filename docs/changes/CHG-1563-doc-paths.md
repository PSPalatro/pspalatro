---
type: change
status: archived
area: project
tags: [chg, doc,paths]
created: |
---

# CHG-1563-doc-paths

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

#1561 gave the corpus a gate for markdown **links** and left the other half of doc drift
unasserted on purpose: backticked repository paths inside prose. A reader told "the screen is
built in `src/ui/ui_grid.c`" cannot click the name, and when the file moved they are simply
misled — nothing failed.

Measured on `main` at `8ce7ee4d` (2026-09-19), live documents only (`docs/` outside the three
dated-record corpora, plus the root `*.md`), with the regex from the issue:

| Defect | Measurement |
|---|---|
| Backticked repo paths that resolve to nothing | **46 occurrences / 42 distinct names across 26 live documents** (the issue measured 42/25 on its own base; four more arrived with the `src/screen/` + `src/ui/` reorganisation and with `docs/roadmaps/v1.6.md`) |
| Never existed at all | 27 of the 42 names describe files this repository has *never* contained — `src/ui/ui_grid.c`, `src/ui/ui_collection.c`, `src/ui/ui_stats.c`, `src/ui/tag_display.c`, `src/ui/ui_subpage.c`, `src/joker_run_table.c`, `src/shop/game_shop.c`, `src/booster_packs.c`, `src/events_actions_planet.c`, `src/game_modifiers.c`, `src/game.h`, `src/graphics.h`, `src/full_deck.c`, `src/dither_channel`, `src/hal/hal_display_wait_vblank`, `src/input/input_blind.c`, `src/input/input_collection.c`, `src/screen/booster-open.c`, `src/screen/collection{,_grid}.c`, `assets/textures_generated/`, `scripts/golden-frame-diff.py`, `tests/ltn0.pgf`, `src/main.o` — the design specs were written against a layout that was never built under those names |
| Moved or removed, but real once | 15 of the 42 names did exist and then moved: `src/ui/ui.h` (removed in `fe9e63ab`), the `assets/svg/` + `assets/textures/` + `assets/atlases/` + `assets/ui_components/` reorganisation (`4d03fc1e`), `assets/svg/sidebar_ingame.svg`, `assets/font_atarismall.fnt`, the two `assets/shop_*.png`, `assets/anim_frames.bin` + `src/main.d` (untracked in `54d85469`), `src/generated/` (`4a7287e1`), the three dead swizzle tools (`ee545e70`) |
| Deliberately absent | 12 distinct names, named 13 times: the build outputs `src/main.o`, `src/main.d`, `src/generated/`, `assets/anim_frames.bin`; the retired directory names `docs/ASSETS.md` exists to map (`assets/svg/`, `assets/textures/`, `assets/textures_generated/`, `assets/atlases/`, `assets/ui_components/`); the dead swizzle tools `tools/svg2psp.py`, `scripts/build-assets.sh`, `scripts/svg-to-psp.sh` |
| Not a repo path at all | `docs/parity-audit-825.md` backticked a deleted **branch** name (`docs/825-parity-sweep`), which the pattern reads as a path |
| No enforcement | nothing asserted that a backticked path resolves |

## Approach

1. **Per document, one of three outcomes** — not a bulk rewrite. Where the path moved, point at
   the file that does the job now (grepped by symbol, not by name, because the specs' references
   were written against a `src/screen/` layout that does not exist): `src/joker_run_table.c` →
   `src/events_joker_table.c` (`joker_run_card_effect()`); `src/game.h` → `src/game_types.h`
   (`struct GameState`); `src/shop/game_shop.c` → `src/game_shop.c`
   (`game_shop_generate_single_item()`); `src/screen/booster-open.c` → `src/screen/booster.c`;
   `src/ui/ui_stats.c` → `src/screen/stats.c`; `src/ui/tag_display.c` → `src/screen/ingame.c`
   (`game_draw_tag_queue()`); `src/input/input_blind.c` → `src/input/input_game.c`
   (`game_input_update_blind()`); `src/ui/ui.h` → `src/ui.h`; `src/graphics.h`
   (`FONT_ROLE_*`) → `src/types.h`; `src/dither_channel` → `src/quant.c`;
   `src/hal/hal_display_wait_vblank` → `src/hal/hal_display.c`; `src/full_deck.c` →
   `src/game.c` (`game_init_full_deck()`); `assets/svg/` → `assets/generated/svg/`;
   `assets/textures_generated/` → `assets/generated/svg-out/`; `assets/textures/` →
   `assets/originals/textures/`; `assets/font_atarismall.fnt` →
   `assets/runtime/fonts/font_atarismall.fnt`; the two `assets/shop_*.png` →
   `assets/originals/`; `scripts/golden-frame-diff.py` → `make golden-test` /
   `scripts/golden-sweep.sh`.
2. **Where the thing is gone, say so in prose.** `src/ui/ui_collection.c` and
   `src/screen/collection.c` never existed — the collection tree is built by
   `ui_build_collection()` in `src/ui/ui_builders.c`, and the entry says that. Same for the
   planet/tarot/spectral dispatch (`automated_event_use_*()` in `src/events_actions*.c`), the
   voucher effect checks (`src/util_shop.c` + `src/game_util.c` — there is no modifiers file), the
   tag queue overlay, and `docs/audit/PARITY-DEPTH-AUDIT-2026-09-07.md`, which was never committed
   to this tree.
3. **Where the path is deliberately absent, keep it and say so.** `docs/ASSETS.md` keeps the
   retired-names table (it is the map from old name to real location), and the generated paths stay
   named — each on a line that says it is generated, retired or dead.
4. **`scripts/check-doc-index.py` grew check 6**: every whole backticked `docs/ src/ scripts/
   tests/ tools/ assets/ specs/` path in a live document must resolve, with the deliberately-absent
   set allow-listed **by name** in `ABSENT` (each entry carrying why). An allow-listed path is
   accepted only while the prose around it still says it is absent (`ABSENT_CUE`) — a name on a
   hidden list, with a line that reads like a live path, is the defect this change exists to stop.
   The cue is read from the line with the path tokens removed, because `src/generated/` is itself
   spelled "generated" and would otherwise supply its own excuse.
5. **`tests/unit/check_doc_index_selftest.sh` grew three cases** (12 total): the dead path in prose
   fails, an allow-listed path with no cue fails, an allow-listed path whose line says it is
   generated passes. Both new failures were also driven by hand against this tree and reverted.
6. **`scripts/pre-merge-check.sh` step 0h** names the new scope in its pass/fail lines.
7. **Not widened in this change**: a code span carrying a line suffix (`src/game.c:120`) is a code
   location rather than a path reference and is out of check 6's scope, as the script header now
   says. It is a real class (a stale line number is a smaller lie than a stale filename) and is left
   for its own audit rather than smuggled in.

## Tasks

- [x] 33 of the 46 findings repaired in place, per document, against the tree that exists
- [x] `scripts/check-doc-index.py` check 6 + the `ABSENT` allow-list (12 names, each with a reason)
- [x] `tests/unit/check_doc_index_selftest.sh` cases 10–12
- [x] `scripts/pre-merge-check.sh` step 0h text updated
- [x] The 12 deliberately-absent names marked as such where they appear

## Verification

- [x] `python3 scripts/check-doc-index.py` — clean on the branch (90 documents reachable)
- [x] `bash tests/unit/check_doc_index_selftest.sh` — 12 cases, each rule driven to failure
- [x] Check 6 driven by hand against this tree: a dead path appended to `docs/UI_DESIGN.md` fails
      with `dead path: …`; the cue removed from the `src/main.o` line fails with
      `unmarked dead path: …`; both reverted, tree clean again
- [x] The issue's own repro script re-run on the changed tree: 13 occurrences remain, all 12 names
      allow-listed and marked
- [x] `bash scripts/check-context.sh`, `make check-docs`, `bash scripts/check-chg-record.sh`

## Context sync

- [x] Yes — updated:
  - [x] `scripts/check-doc-index.py` (its header is where the rules are documented)
  - [x] `docs/ASSETS.md`'s retired-names table stays as the register the allow-list mirrors
  - [x] `docs/project/WORKFLOWS.md` — no command changed (`make check-docs` already runs the gate)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

**Why an allow-list and not a cue alone.** A cue on its own ("this doc says the path is dead") is a
one-word escape: any dead path could keep its backticks by adding "previously". The allow-list makes
the exception a deliberate edit in the script, and the cue makes it visible to a reader. Both are
required for the same path.

**Why the sources were grepped by symbol.** The design specs referenced a `src/screen/` +
`src/ui/` layout that was never built under those names, so a pure rename map would have pointed at
nothing again. Repairs were made against the function that does the job (`ui_build_collection()`,
`joker_run_card_effect()`, `game_draw_tag_queue()`, `automated_event_use_planet()`), which is stable
under the next file move.

**What this check still cannot see.** A path written without backticks, and a path inside a code
span that carries a suffix (`src/game.c:120`). Both are stated in the script header rather than
implied.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
