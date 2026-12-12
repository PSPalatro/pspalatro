---
type: change
status: archived
area: project
tags: [chg, golden,readme,anchor]
created: |
---

# CHG-1358-golden-readme-anchor

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-11 |
| Last updated | 2026-09-11 |
| Owner | build agent |

## Context

`tests/integration/golden/README.md` closed its capture section with a present-tense claim: the
committed golden is "the byte-exact main-menu frame 120 (sha256 `3e98fde0…`, build
`v0.14.2-360-g87b1e043`)".

CHG-023 (#1353) had already re-anchored both frames. `golden.json` in force on `main` carries
menu `bd35b485…` and title `67a66211…`, both `game_build` `v0.14.2-570-g6bd0c898`, so the README
pointed a reader at a retired developer-line build whose commit is not in this repository —
follow it and you cannot reproduce the frame the document promises.

CHG-1355 found this while running the pre-merge gate on `main` and recorded it as an out-of-scope
follow-up instead of widening its own diff. This is that follow-up.

Why it drifted: the paragraph quoted shas by hand. A hand-copied anchor has no link to the
artifact it describes, so re-anchoring orphaned it silently. Same failure shape as a hand-taken
CHG id (#1355) — a value that should derive from one source, written into prose, going stale with
nothing to catch it.

## Approach

- Replace the claim with the live anchor for **both** screens, and name `golden.json` as the
  authoritative record: the paragraph now tells the reader to take the anchor there rather than
  from the prose, and records that the shas quoted in it went stale once.
- Leave the surrounding capture narrative (the PSP-22 GE block-transfer fix) untouched — correct
  and unrelated.
- Leave the historical `3e98fde0…` / `g87b1e043` mentions in `CHG-023` and in `golden.json`'s
  `provenance` exactly as they are: they document the *old* anchor reproduced byte-exactly at
  `32febd04`, which is the evidence that the re-anchor was faithful rather than a regression.
- Close the loop in `CHG-1355`'s Notes, which listed this as open, so no record on `main`
  describes a state that no longer exists.

## Tasks

- [x] README: live anchor for both screens + point at `golden.json`
- [x] `CHG-1355` Notes: mark the follow-up fixed
- [x] `git grep` proof that no present-tense stale reference remains
- [x] Pre-merge gate green on this branch's record

## Verification

- [x] Build passes (`make clean && make`) — via `PSP_LATRO_SKIP_CPPCHECK=1 scripts/pre-merge-check.sh`
- [x] Tests pass (`make test`) — host suites, same run
- [x] `git grep -nE '3e98fde0|87b1e043'` after the change returns four hits, all historical:
  `CHG-023` (×2, the superseded anchor as reproduced at `32febd04`), `golden.json`'s `provenance`
  (the old menu sha inside the narrative), and this README paragraph naming the retired build as
  the thing CHG-1358 corrected. No present-tense claim survives in `tests/`.
- [x] `bash scripts/check-chg-record.sh` → `✅ change record ok (1 record(s), 1 row(s) added)`,
  rc=0 — the first real use of the gate added in #1356.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `.opencode/agents/context/<role>.md` (if file ownership changed)
  - [ ] `.opencode/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `.opencode/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- The README now tells the reader to trust `golden.json` over its own prose, which is what stops
  the next re-anchor from leaving a dead sha behind. A document that quotes a derived value is a
  document that will lie after the next regeneration.
- Not fixed here: `main` still has no `VERSION` file, so the VERSION-based versioning lives
  only on `project-isolation/psp-self-contained` (CHG-1355 Notes item 2). The EBOOT title half
  of that note was fixed on `main` by CHG-1362 (#1362) while this branch was open.
- Merging `github/main` into this branch mid-flight brought two siblings that touched the same
  files: #1359 added the stage-screen goldens (so the README paragraph was rewritten again, this
  time to avoid enumerating screens or builds at all) and both #1359 and #1362 appended
  `INDEX.md` rows, which conflicted with this record's row. Resolution keeps all three rows in
  id order.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
