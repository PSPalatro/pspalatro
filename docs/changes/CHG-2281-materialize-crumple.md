---
type: doc
status: done
area: project
tags: [chg, anim, audio, 2281]
---

# CHG-2281-materialize-crumple

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

The coverage audit's headline (37 rows — 35 wired, 2 partial) mis-verdicts both
partials, and the wrong number propagated into the diagrams README. §3.8's sound
was wired all along (the audit searched for a literal `SFX_MATERIALIZE` the port
deliberately never added); §2.2's tilt branch is mouse-only, deliberately
unported. The one real gap: reference materialize plays whoosh AND crumple, the
port played only whoosh at `entity_event.c:1227` — while sibling sites play the
pair. One line, audio-only.

## Approach

One-line crumple layer under the existing dedup gate, mirroring the adjacent
whoosh call (pitched variant, vol 0.8, jitter 1.2–1.4 per `card.lua:2216`).
`SFX_CRUMPLE` already in the enum, mapped, and deployed — no new asset.
Verdict corrections are dated appends (point-in-time history), never rewrites.

## Tasks

- Add crumple layer at entity_event.c:1227 under the dedup gate
- Correct §2.2/§3.8 rows + add dated re-verdict (37/37/0) to the coverage doc
- Correct the propagated 35/2/0 headline in the diagrams README
- Verify: builds, suite green; audibility is hardware/ear work (#1063)

## Verification

- [ ] Build passes (normal EBOOT)
- [ ] Tests pass (`make test`)
- [ ] Ear check deferred: headless captures no audio; audibility is #1063 hardware work.
  Wiring evidence: same gate/call shape as the proven whoosh line, enum mapped
  (`crumple1.ogg`), sibling sites already play the pair.

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — code change is one call; docs corrected in place per history rule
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
