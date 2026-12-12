---
type: change
status: done
area: build
tags: [chg, build, makefile, pbp, icon, dependency, 2140, 1589, 2137]
created: |
---

# CHG-2140-eboot-media-dependencies

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

`EBOOT.PBP` packed `assets/ICON0.PNG` and `assets/PIC1.PNG` on every build and
declared a dependency on neither. `make -p` read, on pristine `github/main`:

    EBOOT.PBP: pspalatro.elf PARAM.SFO

PSPSDK's `build.mak:209` declares that rule with only the ELF and the SFO, while
the recipe immediately below (211-213) passes all five media variables to
`$(PACK_PBP)`. Consumed but not depended upon.

The failure is silent and total: a re-skinned icon or splash is committed, looks
applied in the source tree, and is absent from the shipped binary — with a
successful build and no warning. No verification path in the project can see it,
because those PNGs are not compiled, the host suite never reads them, and the
goldens capture frames drawn from separately deployed assets.

Same lesson as #1589 (a second build surface nothing gated) and #2137 (the SFO
stamp): a PSPSDK-supplied rule with no dependency on the values it consumes.

## Approach

Add the media as prerequisites on the EBOOT rule, filtering out `NULL`:

    EBOOT_MEDIA := $(filter-out NULL,$(PSP_EBOOT_ICON) $(PSP_EBOOT_ICON1) \
                              $(PSP_EBOOT_PIC0) $(PSP_EBOOT_PIC1) $(PSP_EBOOT_SND0))
    $(PSP_EBOOT): $(TARGET).elf $(PSP_EBOOT_SFO) $(EBOOT_MEDIA)

The `NULL` filter is load-bearing, not tidiness: `build.mak` leaves unset media as
the literal string `NULL`, and `NULL` is not a file, so depending on it would make
the rule unbuildable wherever that variable was never assigned.

I chose the prerequisite edge over a `FORCE`-style phony dependency the issue also
offered. A phony prerequisite rebuilds the EBOOT on *every* `make` — correct, but
it pays a full strip-and-pack to prove nothing changed, and it would mask the
dependency rather than declare it. The edge is what `make -p` can show.

## Tasks

- [x] Confirm the defect against pristine `github/main` before changing anything
- [x] Add the media prerequisites, filtering `NULL`
- [x] `tests/unit/check_eboot_media_deps_selftest.sh` — 8 checks incl. a mutation
- [x] Wire `check-eboot-media-deps` into `make run`
- [x] Prove the pixel reaches the artifact end-to-end

## Verification

**`make -p` after the change:**

    EBOOT.PBP: pspalatro.elf PARAM.SFO assets/ICON0.PNG assets/PIC1.PNG

**End-to-end, with a real pixel edit.** Pixel (5,5) of `assets/ICON0.PNG` set from
`(0,0,0,255)` to `(255,0,255,255)`, rebuilt, then restored and rebuilt:

| icon | `make EBOOT.PBP` | `md5 -q EBOOT.PBP` |
|---|---|---|
| magenta pixel | **pack-pbp ran** | `af10d6d992237496a651d7dcd0a94172` |
| pristine | **pack-pbp ran** | `0d917a3d6af659cae42d3d8fc3bd2d12` |
| pristine, second build | *nothing ran* | `0d917a3d6af659cae42d3d8fc3bd2d12` |

The two artifacts differ, so the pixel reaches the binary; and the third row shows
the dependency does not make every build repack. On filed `main` the first row ran
no packing step at all and produced a byte-identical file.

Control — **8 checks, 8 passed**, and **3 fail on unfixed `github/main`**:

| arm | required | got |
|---|---|---|
| A1 | `make -p` prints an EBOOT rule | ok |
| A2 | depends on `assets/ICON0.PNG` | **FAIL on main**, ok here |
| A3 | depends on `assets/PIC1.PNG` | **FAIL on main**, ok here |
| A4 | the ELF prerequisite survives | ok |
| B1 | `NULL` defaults filtered out | **FAIL on main**, ok here |
| B2 | `make -n EBOOT.PBP` resolves | ok |
| C1 | the mutant Makefile differs | ok |
| C2 | removing the line drops the media | ok |

Arm C is why the control reads `make -p` rather than grepping the Makefile. The
defect here is an absence, so a text match would pass on a prerequisite written in
a comment or shadowed by a later assignment. `make -p` prints make's own resolved
database, so only a live edge appears there — and deleting the one line makes the
media vanish from it.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

**The inverse half of #2140 is still open.** The fix makes a changed icon *reach*
the EBOOT. It does not assert that the packed bytes match the source PNG, so a
corrupt or stale `EBOOT.PBP` sitting in a deploy directory is still not caught —
the issue names this as a second defect and this change does not address it.

**`assets/PIC1_converted.png` is unrelated** to the prerequisite: it is the
converted source the pipeline generates, and `PSP_EBOOT_PIC1` points at
`assets/PIC1.PNG`. The pre-existing "not referenced by manifest.json" warning in
the gate is a separate matter and was left alone.

Refs: #2140 (this work), #1589 (the ELF side of the same lesson), #2137 (the SFO
stamp, same root cause).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]