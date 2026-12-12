---
type: change
status: archived
area: project
tags: [chg, agents,md,refresh]
created: |
---

# CHG-1371-agents-md-refresh

| Field | Value |
|-------|-------|
| Created | 2026-09-12 |
| Last updated | 2026-09-12 |
| Owner | build agent |

## Context

`AGENTS.md` on main tells an arriving agent two things that are no longer true, and omits the one system every session has to rediscover (#1371).

**The wrong line is in the section that matters most.** `## Issue Closure` asserts the repo "carries two integration lines (`github/main`, `project-isolation/psp-self-contained`)". There is one: `git merge-base --is-ancestor github/project-isolation/psp-self-contained github/main` says every one of its commits is contained, and its remote branch was retired on 2026-09-12. This is not cosmetic — the section defines when a fix counts as landed, so naming a second line invites exactly the mistake it exists to prevent (#1252, tracked by #1339).

**Nothing on main documents the versioning scheme.** `VERSION` (a bare integer) replaced the fixed `v0.14.2`, but no context file records it, so each session rediscovers it. Two properties are only learnable the hard way: the bump is manual by design, so the number decays on every merge that skips it; and `make bump` prints its success line unconditionally, so a rejected commit still reports "committed — push when ready" while the number sat uncommitted on disk.

## Approach

- Replace the two-integration-lines sentence with the single-line fact, keeping the history that explains why the section exists (#1349 retirement, #1252).
- Add a `## Versioning` section: `VERSION` as the single source of truth; `make version`'s four fields (build number, display tag, commit, build string); `make bump` as the manual `PREV+1` increment; the EBOOT title derivation (`PSP_EBOOT_TITLE = PSPalatro $(VERSION_TAG)`, `VERSION_BASE := $(shell cat VERSION)`); and the two traps — silent decay and the unconditional success line.
- Documentation only. No code, no build, no behaviour change, and nothing in the tree reads `AGENTS.md`.

## Tasks

- [x] correct the integration-line claim in `## Issue Closure`
- [x] add the `## Versioning` section
- [x] change record + INDEX row

## Verification

- [x] `bash scripts/check-chg-record.sh` → exit 0
- [x] `bash scripts/check-context.sh` → exit 0
- [x] `git diff --stat github/main` → 3 files: `AGENTS.md`, this record, `INDEX.md`

## Context sync

- [x] Yes — updated:
  - [x] `AGENTS.md` (the context file this change is about)

## Notes

- Found while closing out the version bump, in the same sweep that found three open issues belonging to another repo (#1234, #1236, #1237) and two whose premises no longer match main (#1295's CI triggers, #1297's sanitizers).
- Deliberately out of scope: a note that repo Actions is disabled (`{"enabled": false}`, workflow `disabled_manually`, last runner-backed run 2026-08-21). True today, but it is #1295's subject and inverts the moment it is switched on.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
