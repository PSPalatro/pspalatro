---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2641-pspsdk-eboot-media

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-02 |
| Last updated | 2026-12-02 |
| Owner | build agent |

## Context

`docs/pspsdk/README.md` presented `PSP_EBOOT_ICON = NULL` as the project's build flag. That was
accurate until #2634 (`461dc148`, merged `f1d58df5`), which pointed both media variables at
generated, committed PNGs and wrapped `PACK_PBP` in `tools/pack-pbp-checked.sh`. Following the
page now hands `NULL` to `pack-pbp`, writes a zero-width ICON0, and the post-pack check refuses
the artifact — a documented instruction that can only fail.

## Approach

Correct the snippet in place rather than rewriting the page: the two default media values, one
sentence saying where the PNGs come from and that they are committed, one saying `NULL` is
refused, and the override the Makefile still honours (`make PSP_EBOOT_ICON=… PSP_EBOOT_PIC1=…`).
The `#2634` make-time guard is left alone — the defect was the document, not the code.

## Tasks

- [x] Filed #2641 with the line, the commit that changed the behaviour, and the observed refusal
- [x] `docs/pspsdk/README.md` build-flags snippet corrected; override example added

## Verification

- [x] `make -n EBOOT.PBP` packs `assets/generated/svg-out/eboot_icon.png` and `eboot_bg.png` (no `NULL` icon)
- [x] `make -n EBOOT.PBP PSP_EBOOT_ICON=…` shows the override reaching the pack command
- [x] `make -C tests/unit check-eboot-icon` → 19 checks, 19 passed
- [x] `scripts/check-eboot-icon.py` on a prepared PBP with a zero-width ICON0 → exit 1, "ICON0 is empty"
- [x] Same checker on a prepared PBP carrying the generated PNGs → exit 0, `ICON0 144x80`, `PIC1 480x272`
- [ ] No full build: the defect is documentation; the pack path is exercised by the prepared PBPs above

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

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
