---
type: doc
status: done
area: project
tags: [hygiene]
---

# CHG-2321-dead-c-helpers

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-14 |
| Owner | build agent |

## Context

Prune dead C helper functions in src/ that have no callers. Hygiene R-7 from #2310.
C-only inventory.

## Approach

Cross-file git grep usage scan over src/*.c/.h. Remove helpers whose only reference is definition. Build + host tests to confirm.

## Removals

| Symbol | File | Justification |
|--------|------|---------------|
| audio_ogg_stream_read | src/audio.c | Only definition; `git grep -- src` 0 hits after. Streaming path superseded by whole-file load (#1825); no macro guard. |
| audio_ogg_stream_seek | src/audio.c | Same as above. |
| audio_ogg_stream_close | src/audio.c | Same as above. |
| audio_ogg_stream_tell | src/audio.c | Same as above. |
| game_draw_voucher | src/draw_gameplay.c | Only definition; shop uses game_draw_voucher_hint, not this. No macro guard. |
| game_draw_booster | src/draw_gameplay.c | Only definition; shop uses game_draw_booster_hint/frame/items path. No macro guard. |
| graphics_load_bmfont_from_data | src/graphics.c | Only definition; no callers, no macro guard. File-based loader remains. |
| make_carousel | src/ui/ui_settings.c | Static, only definition, zero call sites. No macro guard. |

Macro-path check (issue method step 3): none of the 8 sit behind `#ifdef`/`#if` config paths — plain top-level definitions, so no guard needed.

Gate-required bookkeeping (not scope creep): scripts/cppcheck-baseline.txt renumber (graphics.c -58 lines), docs line-cite fixes (ui_settings.c -18 lines), golden.json clang-format normalize (check_golden_json_style.sh).

## Tasks

- [x] Identify dead helpers
- [x] Remove them
- [x] Build + tests

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make -C tests/unit run`)
- [x] `make pre-merge-check` green (log <local>/tmp/scratchpad/premerge2.log)
- [x] `git grep` for each removed symbol returns 0 in src/
- [ ] Visual verification (if UI change) — N/A, pure deletion, no visual change

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed (via pre-merge-check step 0b)

## Notes

Code-review (post-PR) findings fixed: settings-modal duplicate `:798` cite → `:766`/`:798`; audio.c dangling section header removed; this record filled with per-entry table + macro proof.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
