---
type: change
status: archived
area: project
tags: [chg, gen,textures,retired,path]
created: |
---

# CHG-1468-gen-textures-retired-path

| Field | Value |
|-------|-------|
| Created | 2026-09-15 |
| Last updated | 2026-09-15 |
| Owner | build agent |

## Context

`src/generated/` is a retired path. CHG-1072 moved the generated texture carrays to
`build/generated/` (under `build/`, which `.gitignore:8` covers), and #1317 untracked what was
left, so nothing on `main` is tracked there and no build step writes there.

Yet the canonical checkout had accumulated **51 untracked files / 45 MB** under it, all
timestamped 7 Sep. They have exactly one producer: `scripts/gen-textures.sh`, a three-line
wrapper whose header asserted two things that are both false:

1. *"Both the PSP Makefile and tests/unit/Makefile call it"* — they do not. Root
   `Makefile:99` and `tests/unit/Makefile:516` both call the generator directly, with the
   CHG-1072 destination: `python3 tools/build_textures.py --outdir build/generated`
   (`TEX_GEN_DIR := build/generated`).
2. *"src/generated/ is gitignored"* — it is not; no rule on `main` covers it, which is why the
   stale output shows up as untracked dirt in every `git status`.

So the script is a dead entry point that is wrong in its stated premise and writes to a path
the project has already retired: the same accident #1072 and #1317 cleaned up once, with
nothing left to notice it recurring.

## Approach

**Delete the wrapper** rather than repoint it.

- Nothing invokes it. A tree-wide sweep finds exactly one mention of `gen-textures` outside
  `.git/` — `docs/changes/CHG-1315-reconcile-isolation-line.md:92`, a dated record, which the
  current-docs rule exempts.
- Repointing would add a *second* way to do what `make` already does on demand (the carray rule
  regenerates when the manifest, the generator, or a source PNG is newer than the output), and
  keep a wrapper whose header comment is untrue. One mechanism, not two.
- The generator itself is untouched: `tools/build_textures.py` keeps its own
  `build/generated` fallback and stays reachable through both Makefiles.

Deletion removes the retired path's only writer, which is the defect. This lane does **not**
delete the 45 MB already sitting at `src/generated/` in the canonical checkout: that is
untracked local state belonging to whoever ran the script, it is inert (no consumer — both
builds include `-Ibuild`), and it is regenerable into `build/generated/` on demand. Flagged
for the owner instead of discarded.

## Tasks

- [x] Confirm the script is genuinely orphaned (tree-wide reference sweep, both Makefiles
      checked for a call — they inline the generator instead)
- [x] `git rm scripts/gen-textures.sh`
- [x] Change record + INDEX row (id 1468, matching filename and H1)

## Verification

- [x] Tree-wide sweep before deletion: no current doc, script, hook, Makefile or CI workflow
      names `gen-textures`; the single hit is a dated record
- [x] `bash scripts/check-chg-record.sh` — passes
- [x] `bash scripts/check-context.sh` — passes (no current doc names the retired path)
- [x] `bash scripts/pre-merge-check.sh` with `PSP_LATRO_SKIP_CPPCHECK=1` — all steps passed
- [x] `make` — the build still generates carrays into `build/generated/` (the wrapper was
      never on that path)
- [x] No `.c`/`.h` changes: no test or visual surface is touched

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

- **The ambiguity that surfaced while building this lane is real, and worth a follow-up.** The
  canonical checkout has a *local branch* named `github/main` (reflog:
  `fetch github main:github/main: storing head` — an ad-hoc fetch whose unqualified
  destination created a branch). Because git resolves `refs/heads/` before `refs/remotes/`,
  the bare name `github/main` is ambiguous: `git worktree add … github/main` fails with
  `fatal: ambiguous object name`, and `git rev-parse github/main` can silently read the stale
  local branch after a fetch. The documented base ref in `GIT_WORKFLOW.md` is `github/main`, so
  this breaks the standard bootstrap command for every session. Not fixed here (local state,
  not a repo change); the lane was created with the explicit `refs/remotes/github/main`.
- Follow-up from #1468's original proposal, recorded so the choice is not re-litigated:
  repointing was the initial suggestion; the reference sweep above is what changed it to
  deletion.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
