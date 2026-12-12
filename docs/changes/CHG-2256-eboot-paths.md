---
type: doc
status: done
area: project
tags: [chg, harness, qa, golden, 2256]
---

# CHG-2256-eboot-paths

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

`make golden-test`/`golden-sweep` and `tests/integration/qa_case.sh` both drove
root `EBOOT.PBP` with different builds (RENDER_TEST+FRAMEBUFFER_DUMP vs
QA-input). Twice a RENDER_TEST build left in the tree was reused by qa_case.sh:
`draw_us: 0` on every frame, mid-script guest exits — reading exactly like a
draw-path regression. #2189 landed detection (the QA runner refuses dump-builds
and rebuilds); this change removes the need for it by giving each tool its own
output path. The detection stays as the backstop for a stale or hand-placed
binary.

## Approach

Variant roots, mirroring the DEV precedent: `build-qa/main.o` compiled with
`QA_CFLAGS` (base CFLAGS plus the driver define, unconditional — the CLI
define is filtered out so the stamp is identical whether or not the caller
passes the flag), own `build-qa/.makeflags` stamp, own `pspalatro_qa.elf`,
explicit `EBOOT_QA.PBP` pack step. `tex_manifest.o` is shared (data-only,
flag-independent). `EXTRA_CLEAN` covers the new artifacts. `qa_case.sh` points
`QA_EBOOT` at `EBOOT_QA.PBP` and builds it by target (flags baked in); golden,
deploy, and hardware paths keep `EBOOT.PBP` untouched.

## Tasks

- Add QA variant roots + EBOOT_QA.PBP target to the Makefile (mirror DEV shape)
- Point qa_case.sh at EBOOT_QA.PBP; keep the #2189 marker detection as backstop
- Prove variant independence: alternating builds never rebuild the other side
- Prove end-to-end: QA case, golden screen, QA case with no build between them
- Run make test + pre-merge-check; write this record

## Verification

- [x] Build passes — `EBOOT_QA.PBP` rc=0; carries driver string, no dump strings
- [x] Variant independence — alternating builds never touch the other's objects
- [x] End-to-end — QA case PASS, golden settings within tolerance, QA case PASS
  again, with zero "building QA EBOOT" lines (no rebuild between tools)
- [ ] Tests pass (`make test`)
- [ ] Pre-merge gate green

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- The pack recipe arg order was verified against the working build log, not the
  DEV rule alone: `SFO ICON ICON1 PIC0 PIC1 SND0 ELF PSAR` (an extra NULL
  drafted first, caught on count).
- `make clean` coverage comes free via `EXTRA_CLEAN` (SDK clean consumes it).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
