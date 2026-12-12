---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2677-deploy-card

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-04 |
| Last updated | 2026-12-04 |
| Owner | build agent |

## Context

Writing a build to the memory card took six manual steps on 2026-12-03/04, and three went wrong at
least once: a stale EBOOT was copied (the landing gate had rebuilt it for the worktree's folder); an
EBOOT whose `ASSET_ROOT` named a folder that did not exist on the card launched and red-screened at
`archive_open`; an SFO shape the console refuses was written before #2673 landed; and a copy was
trusted without a hash check. Three entries also ended up with the same title, so "which icon is the
game" was a genuine question on the console.

## Approach

`make deploy-card CARD=<local> [NAME=PSGame]` runs `scripts/deploy-card.sh`, which asserts the
artifact against the destination **before** writing:

- the SFO's key order equals `mksfoex`'s default order (the console refuses any other, #2670);
- `DISC_ID` matches `^PSPA[0-9]{5}$` and leaves room for its terminator in the slot;
- `MEMSIZE` is present and `2` (its loss produced a 32 MB build, #2658);
- the EBOOT's `ASSET_ROOT` equals `ms0:/PSP/GAME/<NAME>` for the folder being written.

Then it copies to `EBOOT.PBP.part`, syncs, renames, deletes AppleDouble files, and verifies by sha256
before ejecting. It reports whether `Balatro.exe` is beside the EBOOT, because its absence is a red
screen at `archive_open`, not a successful deploy.

`--dry-run` performs every assertion and writes nothing, which is also how the checks are tested
against a deliberately wrong artifact.

## Tasks

- Add `scripts/deploy-card.sh` with the four artifact assertions and the verified write.
- Add `make deploy-card`, defaulting `NAME=PSGame`, forwarding `DEPLOY_CARD_ARGS`.
- Prove it accepts a good artifact and rejects both failure modes.

## Verification

- [x] Accepts the merged main build: SFO order ok, `DISC_ID=PSPA00001`, `MEMSIZE=2`,
      `ASSET_ROOT ms0:/PSP/GAME/PSGame`
- [x] Rejects the `-s`-ordered SFO — the exact shape the console refused (#2670) — naming the order
- [x] Rejects a build whose `ASSET_ROOT` names a different folder than the destination
- [x] `make deploy-card CARD=<local>/tmp NAME=PSGame DEPLOY_CARD_ARGS=--dry-run` builds and asserts cleanly
- [x] Integer SFO fields (`MEMSIZE`) are decoded as integers: the first version read it as an empty
      string and failed its own assertion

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
