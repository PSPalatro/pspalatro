---
type: change
status: archived
area: project
tags: [chg, conflict,marker,gate]
created: |
---

# CHG-1502-conflict-marker-gate

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |

## Context

A rebase whose conflicts are resolved with `git add` alone commits the markers, and nothing objects.
The fast lane runs at *commit* time, not at rebase time, and a file carrying both sides of a conflict
reads as plausible in a diff — so the failure is invisible to every check the repo had.

Two near-misses in two days, both caught by a human reading the file afterwards:

- CHG-1453's record closes with an instruction to the next reader: *"Resolving it by `git add` alone
  commits the conflict markers … Check `git show HEAD:docs/changes/INDEX.md | grep -c '<<<<<<<'` after
  any such rebase. There is no gate in this repo that greps tracked files for conflict markers; that is
  a cheap one to add."*
- The #1490 landing (2026-09-17) rebased onto a moved `main` and conflicted in `docs/changes/INDEX.md`
  and `Makefile` — the same class, in the same file, resolved by hand.

The gap is narrow but real: markers in a `.c`/`.h` file break the build loudly and CI would catch them,
so what goes unchecked is markers in **docs and data** — exactly where the two near-misses were.

## Approach

`scripts/check-conflict-markers.sh`, wired into both local lanes:

- **Only the two unambiguous markers**, anchored at the start of a line: `<<<<<<< ` (seven characters
  plus a space) and `>>>>>>> ` (eight). Bare `=======` is deliberately **not** flagged — it is a valid
  setext heading underline in Markdown, which this repo's docs use, so flagging it would trade a silent
  failure for a loud false one. Either unambiguous marker is proof enough that a conflict was committed.
- **The index and the working tree**, because the two lanes have different subjects: the pre-commit lane
  is about what a commit would contain (`git grep --cached`), the pre-merge gate about what a push would
  carry (`git grep`). Both read tracked content only, so gitignored build output and untracked scratch
  stay out of scope, and `-I` skips binaries. Hits are unioned and de-duplicated.
- **Wiring**: `scripts/pre-commit-checks.sh` runs it as a hard check (**unconditional**, unlike the
  path-gated checks — it is about the content being committed, not about which paths this commit
  touched; measured 356–480 ms), and `pre-merge-check.sh` runs it as step 0g.
- **Not in CI**, deliberately: CI has no job for the repo-hygiene checks (`check-chg-record.sh` and
  `check-context.sh` are local lanes too), and the case CI *could* catch — a marker in C or H — already
  fails the PSP build. Adding a job for it would spend runner minutes to duplicate the local lane.
- `docs/project/WORKFLOWS.md` documents the rule beside the commit-time checks prose.

## Tasks

- [x] `scripts/check-conflict-markers.sh` (index + working tree, two markers, tracked only)
- [x] Wired into `scripts/pre-commit-checks.sh` as a hard, unconditional check
- [x] Wired into `scripts/pre-merge-check.sh` as step 0g
- [x] Documented in `docs/project/WORKFLOWS.md`
- [x] Teeth: a staged marker fails the script *and* the lane; a clean tree passes

## Verification

Six-case matrix, run against the real script (not by inspection):

| case | rc | note |
|---|---|---|
| clean tree | 0 | `ok   no conflict markers in the index or the working tree` |
| marker in a new file, `git add`ed | 1 | `FAIL: 2 conflict-marker line(s)` — counts both `<<<<<<<` and `>>>>>>>` |
| the same file removed again | 0 | no state left behind |
| bare `=======` appended to a tracked Markdown file | 0 | setext underline, not flagged |
| marker appended to a tracked file, **unstaged** | 1 | the working-tree half of the search is live |
| marker in an **untracked** scratch file | 0 | tracked content only |

Lane-level teeth (the wiring, not just the script): with a staged marker, `scripts/pre-commit-checks.sh`
exits **1** and prints `check-conflict-markers   FAIL    356ms`; with it removed, the lane exits **0** and
the row reads `PASS`.

- [x] `shellcheck scripts/check-conflict-markers.sh scripts/pre-commit-checks.sh scripts/pre-merge-check.sh`
      — clean (rc 0)
- [x] Mode matches its siblings (755)
- [x] Fast lane: `check-conflict-markers PASS 480ms`, lane rc 0, `total 3.77s`
- [x] `make pre-merge-check` — see the gate log for the run on this branch
- [x] `bash scripts/check-chg-record.sh` passes
- [x] `bash scripts/check-context.sh` passes

## Context sync

- [x] Yes — updated:
  - [x] `docs/project/WORKFLOWS.md` (the rule beside the commit-time checks prose)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- The check is strict on purpose, and strictness is the point: it has no allowlist, so a document that
  needs to *demonstrate* a marker must quote it inline (as CHG-1453's record and this one do) rather than
  reproduce it at the start of a line. That is a one-word cost at author time against a silent failure at
  merge time.
- Follow-up worth considering later, not done here: the same grep could run as a `post-rewrite`/`post-merge`
  hook so a bad rebase is reported the moment it happens, before any commit. Not done because the commit
  path already blocks it, and hooks that fire on foreign operations are harder to justify than one that
  blocks a commit.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
