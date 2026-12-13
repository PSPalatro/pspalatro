---
type: doc
status: done
area: project
tags: [build, assets, eboot]
---

# CHG-2634-eboot-without-press-kit

| Field | Value |
|-------|-------|
| Created | 2026-12-02 |
| Last updated | 2026-12-02 |
| Owner | build agent |

## Context

`Makefile:542-543` hard-coded the EBOOT's media to `assets/ICON0.PNG` and `assets/PIC1.PNG`.
Both are game-derived — the official Balatro press kit, commit `80a1ddac` (#2607) — and both are
in the 42 paths #2609 excludes from the public tree. On that tree the dependency names a file the
tree does not carry, so every EBOOT build died before packing:

```
$ make -n EBOOT.PBP
make: *** No rule to make target 'assets/ICON0.PNG', needed by 'EBOOT.PBP'.  Stop.
```

This is #1858's failure re-created one directory over (that one was a root-vs-`assets/` path
drift), and it blocks #2610's EBOOT build lane. The opposite "fix" — leave the slots `NULL` —
is worse: `pack-pbp` exits 0 for an empty `ICON0`, so the product would ship with a blank XMB
tile and no gate would say anything.

## Approach

Three parts, each of which can fail on its own:

1. **The media are our art.** `assets/generated/svg/eboot_icon.svg` (144×80) and
   `eboot_bg.svg` (480×272) go through the existing pipeline (`tools/svg2psp.sh` → committed
   PNGs in `assets/generated/svg-out/`). `PSP_EBOOT_ICON`/`PSP_EBOOT_PIC1` default to those
   outputs, so a clean checkout — public or not — packs an icon and a background without owning
   the game. The SVG is the source: a missing output regenerates through the same static pattern
   rule as the other `svg-out/` art. A maintainer who holds the licensed art can still pass it
   explicitly (`make PSP_EBOOT_ICON=assets/ICON0.PNG …`).

2. **The packed artifact is read.** `scripts/check-eboot-icon.py` parses the PBP container and
   reports its `ICON0`/`PIC1` sections; an empty or non-PNG section is exit 1, an unreadable
   file is exit 2 (could-not-audit, never a pass). The Makefile sets `PACK_PBP` to
   `tools/pack-pbp-checked.sh`, so build.mak's `EBOOT.PBP` rule and this repo's `EBOOT_QA.PBP`
   and dev recipes all inherit the assertion from one variable — no second copy of the pack
   command that could drift.

3. **The refusal is pinned.** `tests/unit/check_eboot_icon_selftest.py` builds PBPs from bytes
   (good, no-icon, no-background, non-PNG section, not-a-PBP, truncated) and runs the checker on
   each, then asks `make` what it resolved for the media and the `EBOOT.PBP` prerequisites. It
   is a check fragment, so it joins `make -C tests/unit run` without a list edit.

Dimensions are reported rather than enforced: the press-kit icon is 144×144, not the layout's
144×80, and a local licensed build of it must still pack. Absence is the failure mode this
change exists to refuse; size is printed so a wrong one is visible.

`make check-eboot-media` runs the checker by name against `EBOOT.PBP`, which is what a CI lane
(#2610) or a reviewer can call.

## Tasks

- [x] Generate `eboot_icon.svg` / `eboot_bg.svg` and their committed `svg-out/` PNGs
- [x] Point `PSP_EBOOT_ICON` / `PSP_EBOOT_PIC1` at them, with the licensed-art override documented
- [x] Add `scripts/check-eboot-icon.py` and wire it into every pack via `PACK_PBP`
- [x] Add `make check-eboot-media` and the `check-eboot-icon` unit fragment
- [x] Update the #2140 media-dependency control to the new paths
- [x] Record the change in `docs/ASSETS.md` and `PROVENANCE.md`

## Verification

The four press-kit files were moved out of the worktree (not deleted from the repo) and the
build was run from that state — a fresh worktree, so every object was compiled:

- [x] `make -n EBOOT.PBP` resolves (previously `No rule to make target 'assets/ICON0.PNG'`)
- [x] `make EBOOT.PBP` exits 0; the pack reports `ICON0 1497 bytes PNG 144x80` and
      `PIC1 12023 bytes PNG 480x272`, and the checker prints
      `OK: icon and background are present and decodable`
- [x] `make EBOOT.PBP PSP_EBOOT_ICON=NULL` fails at the pack (exit 2) with
      `FAILED: ICON0 is empty: this EBOOT carries no icon at all`
- [x] `python3 tests/unit/check_eboot_icon_selftest.py` — 19/19
- [x] `bash tests/unit/check_eboot_media_deps_selftest.sh` — 8/8 (the #2140 control, retargeted)
- [x] `make edit-gate`
- [x] `make verify-assets`
- [ ] Full `make test` — not run; the diff adds no `src/` file and the edit gate covers the build
- [ ] Emulator boot — not run; the EBOOT's icon/background are XMB metadata, not a rendered screen

## Context sync

- [x] Yes — updated:
  - [x] `docs/ASSETS.md` — the EBOOT media section and the checker
  - [x] `PROVENANCE.md` — the press-kit rows no longer say "packed into the EBOOT"
  - [x] `docs/project/WORKFLOWS.md` — no command changed (`make EBOOT.PBP` still is the command)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- The SVG pipeline's deploy set copies everything under `assets/generated/svg-out/`, so the two
  EBOOT PNGs also land in the game directory. They are ~14 KB together and nothing loads them;
  splitting the deploy glob for them would be a second copy of the rule, which the pipeline
  checker exists to prevent.
- The old press-kit files are still tracked on `main`; their removal is #2609/#2611's job, not
  this change's. This change only stops the build depending on them. Nothing game-derived was
  added.
- The generated art is deliberately text-free: `rsvg-convert` resolves fonts per host, and a
  build input that changes with the machine is a golden-diff waiting to happen.

## See Also

- [[docs/README|Documentation Map]]
- [[docs/ASSETS|Asset Pipeline]]
- [[HOME|Back to Home]]

## Review follow-ups

Two findings from the merge review, both closed here:

- `tests/unit/check_eboot_media_deps_selftest.sh` keyed its mutation arm on `*ICON0.PNG*`, a string
  this change removed — so the arm passed vacuously. It now keys on `*eboot_icon.png*` and the file
  discriminates again (8 checks, 8 passed).
- `tools/pack-pbp-checked.sh` left a refused PBP on disk, and `make deploy` copies whatever is at that
  path. The refusal now removes the artifact: a refusal that leaves the bad file behind is not a refusal.
  Proven with a stub `pack-pbp`: refused, and the output is gone.
