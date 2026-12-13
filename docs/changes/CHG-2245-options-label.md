---
type: doc
status: done
area: project
tags: [ui, sidebar, golden]
---

# CHG-2245-options-label

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

The sidebar Options label was two nodes ("Opt"/"ions") — a mid-word split visible in the ingame/shop goldens. The spec names it "Options" (Zone 4); at TINY (3x6) it is 21px in a 32px node, so it fits on one line. "Run"/"Info" stays stacked (reference-verified). Not the #2247 seam: #2247 only named ids, positions untouched.

## Approach

Single "Options" node centred in the Options tile; drop the dead userdata-21 placement branch. Extend `test_sidebar.c` (whole-word text, spec rect, ud-21 gone, Run/Info unchanged); revert aborts (verified). Re-record the 5 sidebar-declaring screens from `golden.json` sources (blinds, ingame, shop, cashout, runinfo).

## Tasks

- [x] Merge the label nodes; centre in the tile
- [x] Host assertions incl. rect + ud-21 absence (bite proven: revert SIGABRTs)
- [x] Re-record the 5 sidebar goldens; fix commit + golden commit with game_build on the fix
- [x] Full `tests/unit run` green; land via PR

## Verification

- [x] Build passes (`make clean && make`) — full PSP `make EBOOT.PBP` clean (see below)
- [x] Tests pass (`make test`) — sidebar suite green incl. new assertions; revert aborts; full `tests/unit run` green (see below)
- [x] Visual verification — 5 sidebar goldens re-recorded, each self-verified 0px

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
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
