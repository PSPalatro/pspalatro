---
type: change
status: archived
area: project
tags: [chg, closure,sha,verification]
created: |
---

# CHG-015-closure-sha-verification

| Field | Value |
|-------|-------|
| Created | 2026-09-10 |
| Last updated | 2026-09-10 |
| Owner | build agent |

## Context

An issue was closed as *"Fixed in 236e09c1"* while that commit was reachable only from a
non-main line, and the bug it described was still live on `github/main`: `src/ui/ui_pool.c`
aborted on pool exhaustion on main until PR #1269 merged (#1252, #1339). Nothing in the
process compared a closure's cited sha against the line actually being built, so a false
closure was indistinguishable from a true one — and once closed, the triage queue stops
looking (#1252 sat closed while its fix was an unmerged PR).

The same shape appears in the asset pipeline: an issue can describe a fix that exists on
one integration line while the tree on main still exhibits the bug
(`docs/audit/UI-ASSET-PIPELINE-2026-09-10.md` §1.1, finding L12).

## Approach

Two parts, deliberately small:

1. A rule in `AGENTS.md` — an issue closes as fixed only when the cited fix is reachable
   from `github/main`; merging the PR is the closure event, not writing the fix.
2. `scripts/verify-fix-sha.sh` — the deterministic check that makes the rule enforceable
   without an AI loop. Two modes: a single sha, or `--issue <N>` (reads the issue body and
   comments, extracts fix claims, checks each against the ref).

Rebased and squash-merged commits are matched by patch (`git patch-id`), so a rewritten sha
does not read as a false failure while the same patch is on the ref. A sha that cannot be
verified at all is reported FAILED rather than skipped: "we could not confirm it" must not
read as "it is fine".

## Tasks

- [x] Confirm the failure mode from git rather than from the issue thread
- [x] Add the "Issue Closure" rule to `AGENTS.md`
- [x] Add `scripts/verify-fix-sha.sh` (sha mode, `--issue` mode, patch equivalence)
- [x] List the script in `scripts/README.md`
- [x] Self-test against the historical case and against a rebased merge

## Verification

- [x] `bash -n scripts/verify-fix-sha.sh` — syntax OK
- [x] `--issue 1252` → exit 1: `236e09c1 NOT reachable from github/main` — the historical
      false closure is caught
- [x] `--issue 1269` (merged, branch rebased) → the pre-rebase shas are reported with their
      live branch and the landed shas PASS, i.e. no silent green
- [x] `22b45911` (a sha on main) → exit 0
- [x] `deadbeefdeadbeef` → exit 1, "not present in this clone — cannot verify"
- [x] `--help` → usage from the header comment
- [ ] Build passes (`make clean && make`) — not applicable: no C changed
- [ ] Tests pass (`make test`) — not applicable: the script is not part of the build or the
      host test targets; it was exercised directly, as recorded above
- [ ] Visual verification — not applicable: no runtime behaviour changes

## Context sync

- [x] Yes — updated: `AGENTS.md` (new "Issue Closure" section). `docs/` and `.opencode/project/CONTEXT.md` carry no closure policy to amend.
  - [ ] `.opencode/agents/context/<role>.md`
  - [x] `AGENTS.md`
  - [ ] `.opencode/project/CONTEXT.md` — checked: has no issue/closure section
  - [ ] `.opencode/project/REFERENCES.md`
  - [ ] `docs/ARCHITECTURE.md` — unaffected (no architecture change)
  - [ ] Ran `bash scripts/check-context.sh`

## Notes

- Claim extraction is intentionally narrow: only a sha adjacent to fix-language decides the
  verdict, while every other resolvable sha is listed as a non-gated mention. This is what
  stops the gate from tripping over its own discussion history (#1339's own body quotes a
  claim-shaped sentence about #1252, and is correctly gated).
- The branch attribution for an unreachable sha names the *first* branch found, not every
  branch that contains it. It is a pointer, not an exhaustive containment report.
- Gate issues, not merged PRs: a PR discussion legitimately cites superseded shas, so a
  FAILED verdict there is expected noise.
- A closure citing no sha is still unchecked — the rule covers claims, and says so rather
  than implying coverage it does not have.
- `.opencode/project/GIT_WORKFLOW.md` describes a `develop`/`master`/`origin` flow that no
  longer matches the documented `github/main` + `github/developer` topology. Left alone
  here; it needs its own decision, not a drive-by edit.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
