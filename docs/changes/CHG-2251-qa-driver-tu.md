---
type: doc
status: done
area: project
tags: [chg, qa, input, 2251]
---

# CHG-2251-qa-driver-tu

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

The QA scripted-input driver (~245 lines: parser, step machine, marker IO) lived
mid-file in `src/input.c`, the production input module — contained by its
`#ifdef` but structurally inside a module every player input flows through. This
moves it behind its own file boundary with no behaviour change.

## Approach

Mechanical extraction (line-exact copy): `src/input.c:50-294` → new
`src/input/qa_driver.c` with `global.h`/`qa_input.h` + libc includes (all driver
symbols already resolve through `global.h`'s tree). `src/input.c` keeps a
pointer comment and the two call sites; its `game_util_api.h` include was
driver-only (and redundant via `global.h`) so it goes too. `src/main.c` gains
the unity include beside the other `src/input/*.c` lines. One real interface
change, forced by the move: `qa_input_inject()` was `static`, so it loses the
specifier and gains a header declaration. (`qa_seed_active/value` externs the
issue era knew are already gone upstream — the #2249 rework removed the
storage, nothing references them.) In the unity build this is a file boundary;
under the per-file dev build it is a real TU — which is the point, since that
build catches a missing include the unity build masks (#2247 lesson).

## Tasks

- Extract src/input.c:50-294 to src/input/qa_driver.c (mechanical, verified)
- Leave pointer comment + two call sites in src/input.c; drop redundant include
- Declare qa_input_inject in src/qa_input.h (was static); fix home pointer
- Add unity include in src/main.c; update save_states README pointer
- Verify: normal build has no QA symbols; QA build + boot_menu PASS; make test

## Verification

- [x] Normal build rc=0; `qa_input|qa_log_line|qa_script` symbols: 0 in ELF
- [x] QA build rc=0; `qa_input_inject` is `T` (global, was `static`); `boot_menu`
  PASS against the fresh binary with no rebuild (re-verified post-format-reflow)
- [x] `make test` rc=0 (85/85; dev per-file build proves the new TU self-contained)

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — internal move; no ownership, paths (beyond the move itself), or commands changed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- The first QA build failed (static-vs-extern conflict + missing header in
  input.c) and the contemporaneous `boot_menu` PASS ran against the stale
  pre-move binary — discarded as evidence; the PASS above is against the fresh
  build. A green case proves only the tree that built its binary.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
