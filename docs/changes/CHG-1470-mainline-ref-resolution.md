---
type: change
status: archived
area: project
tags: [chg, mainline,ref,resolution]
created: |
---

# CHG-1470-mainline-ref-resolution

| Field | Value |
|-------|-------|
| Created | 2026-09-15 |
| Last updated | 2026-09-15 |
| Owner | build agent |

## Context

Every gate in this repo resolves the integration line by its **short name** — `github/main`.
Git resolves a short name through `refs/heads/` first, so the moment a local branch carries
that name it wins over `refs/remotes/github/main`, and the scripts silently judge a different
commit. The only signal is a line of stderr that nothing reads:

```
$ git rev-parse --short github/main
warning: refname 'github/main' is ambiguous.
c6e01afc                      # the local branch… while the mainline was e1b09b1e
```

That is what #1468 tripped over: a stray `refs/heads/github/main` (an ad-hoc
`git fetch github main:github/main`) left the canonical checkout resolving the documented base
ref to a commit one merge behind. The consequence is not cosmetic — measured in a throwaway
clone shaped exactly like that checkout (shadow one merge behind the true mainline):

- `scripts/verify-fix-sha.sh a7bafdc6` printed **"NOT reachable from github/main"** (exit 1)
  for a commit that *is* on the mainline. That script's exit code decides whether an issue
  may be closed, so the bug reports landed fixes as unfixed.
- `scripts/session-start.sh` reported **"2 ahead, 0 behind github/main"** for a checkout that
  was even with the line — the first thing a session is told is wrong.
- `scripts/check-unmerged-branches.sh` measured the release audit against the stale commit;
  `scripts/check-chg-record.sh` and `scripts/workflow/chg-new.sh` judged a change record's
  id against a tree that is not the mainline, which is precisely how a duplicate CHG id
  reaches `main` (#1299). `scripts/bootstrap-worktree.sh` reported drift against it too.

`verify-fix-sha.sh` even *printed* the wrong baseline (`ref: github/main @ c6e01afc`) while
looking correct — the failure is invisible to a reader, which is what makes it worth a lane.

## Approach

**One resolver, and no script hands a short name to git again.** `scripts/lib/mainline.sh`:

- `mainline_full_ref <name>` prints a **full refname** (preferring `refs/remotes/<name>`,
  falling back to `refs/heads/<name>`, then tags/shas/`HEAD`), and returns **rc 3** when a
  local branch shadows the name, with a diagnostic naming the branch and the one-line fix.
- `mainline_shadow_note <name>` is that diagnostic, so every caller reports the same text.

Callers then decide, deliberately:

- **Fail closed** where a verdict is produced: `verify-fix-sha.sh` (exit 2),
  `check-chg-record.sh` (exit 1), `check-unmerged-branches.sh` (exit 2, new exit code),
  `workflow/chg-new.sh` (REFUSED, exit 1). A gate that cannot trust its baseline must not
  report success; each message names the shadowing branch and how to clear it.
- **Warn and continue** where the output is advisory: `session-start.sh` and
  `bootstrap-worktree.sh` keep reporting, with the note attached to the drift line.

`verify-fix-sha.sh` keeps a working escape hatch: naming the ref in full
(`verify-fix-sha.sh <sha> refs/remotes/github/main`) is accepted under a shadow.

Two output-honesty defects found in the same file while fixing the class:

- `check-unmerged-branches.sh` printed a 0/1 boolean where it meant a count —
  `❌ 1 branches with unmerged commits found` after listing sixteen (#1432's gate run). It now
  counts, and the exit code is unchanged (`$UNMERGED`).
- The same loop labelled commits *ahead* of the baseline as "N commits behind". Now
  "N commits not in <base>".

Scope notes: `workflow/pre-work.sh` and `workflow/post-fix.sh` take a `--ref main` for an
external checkout tool (multica), not a rev-parse in this clone — a different contract, left
alone. `docs/project/GIT_WORKFLOW.md` gains one pointer to the resolver rather than a restated
rule.

## Tasks

- [x] Sweep every mainline lookup under `scripts/` (7 files, 6 with the defect; the issue named four)
- [x] `scripts/lib/mainline.sh` — the shared resolver
- [x] Wire it into the six callers, each with its own failure policy
- [x] `tests/unit/check_mainline_ref.sh` + wiring in `tests/unit/Makefile`
- [x] Fix the fixture in `tests/unit/check_chg_record_merge.sh` that copies a script without its new lib
- [x] Change record + INDEX row (id 1470, matching filename and H1)

## Verification

- [x] `bash tests/unit/check_mainline_ref.sh` — OK (cases: resolver reports a shadow and names
      `refs/remotes/github/main`; `verify-fix-sha.sh` refuses with rc 2 and still works when the
      ref is named in full; the normal path still PASSes a cited sha; the audit refuses with
      rc 2 and reports a real count; the record gate fails closed)
- [x] **Teeth check** — the same test against `e1b09b1e`'s scripts (with the new lib copied in
      so the fixtures exist) fails on cases 2, 4 and 5, with the messages this record quotes:
      `verify-fix-sha.sh answered rc=1 … must refuse (rc 2)` and
      `❌ 1 branches with unmerged commits found` for one branch
- [x] Before/after in an isolated clone that has the shadow: before → `NOT reachable` (rc 1),
      `2 ahead, 0 behind`, `1 branches`; after → rc 2 naming the branch, `even with github/main`
      plus the note, and `PASSED a7bafdc6 reachable from refs/remotes/github/main` with the
      shadow removed
- [x] `bash tests/unit/…` shell gate set: `check-test-targets`, `check-hook-fast-lane`,
      `check-ci-parity`, `check-chg-record-merge` (the fixture the lib broke), `check-main-c-protection`,
      `check-golden-json-style` — all green
- [x] `bash -n` on all eight touched shell files
- [x] `bash scripts/pre-merge-check.sh` with `PSP_LATRO_SKIP_CPPCHECK=1` — passed
- [x] No `.c`/`.h` changes: no build or visual surface is touched

## Context sync

- [x] Yes — updated:
  - [x] `docs/project/GIT_WORKFLOW.md` (one pointer: the base ref is resolved as a full refname)
- [ ] No — change is internal, no context update needed

## Notes

- **Reproduction recipe** (throwaway, never in the canonical checkout):
  `git clone /path/to/PSP-latro-1 <local>/tmp/demo && cd <local>/tmp/demo && git remote rename origin github`
  → `git update-ref refs/remotes/github/main <true-tip>` → `git branch github/main <old-tip>`
  → run any gate before/after this change.
- The two call sites the issue did not name — `scripts/session-start.sh` and
  `scripts/workflow/chg-new.sh` — came out of the sweep, and both matter: one is the first
  thing a session reads, the other guards against a duplicate CHG id.
- The `resolver` deliberately prefers `refs/remotes/` over `refs/heads/` instead of failing
  outright on *every* ambiguity: a repo with only a local branch named `github/main` is
  reported (rc 3) rather than silently used, and `main` (the plain local branch) still resolves
  as before.
- Known, unrelated and unfixed here: `scripts/sandbox-run.sh` and `scripts/check-assets.sh`
  reference `scripts/lib/retry.sh`, which does not exist in the tree. Flagged for the owner.
- Messages name the ref the caller *used* (`github/main`), while the resolution and every git
  call use the full refname: the sibling fixture asserts on `already exists on main`, and a
  reader should not have to parse `refs/heads/main` to know which baseline was judged. Found by
  the pre-merge gate, which failed on that one assertion before this line existed.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
