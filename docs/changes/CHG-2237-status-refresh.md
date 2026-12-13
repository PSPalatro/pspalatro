---
type: doc
status: done
area: project
tags: [docs, status]
---

# CHG-2237-status-refresh

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-12 |
| Last updated | 2026-10-12 |
| Owner | build agent |

## Context

`docs/STATUS.md`'s generated queue block read `5 open issues, 1143 closed, 1011 merged PRs` against `1deeafc5` (2026-10-11); reality at regeneration time is 3 open (#1063 hardware, #2236 anim, #2237 this issue). Freshness is not gated by design — `doc-status.py --check` validates only the stamp — so the drift was silent until read.

## Approach

Regenerate with the sanctioned `make status` (rewrites the two generated blocks, nothing else), keep this change record, verify stamp + docs gate, land via PR. No prose touched, so no judgement on the page can rot in this change.

## Tasks

- [x] Run `make status` against current `github/main`
- [x] Confirm the queue line agrees with `gh issue list --state open`
- [x] Verify `doc-status.py --check` + docs gate, land via PR

## Verification

- [x] Build passes (`make clean && make`) — n/a, no buildable code touched (generated docs block + change record only)
- [x] Tests pass (`make test`) — `doc-status.py --check` exit 0; `check-doc-index.py` green (see below)
- [ ] Visual verification (if UI change) — n/a, no UI touched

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
