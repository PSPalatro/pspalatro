---
type: change
status: done
area: tooling
tags: [chg, tooling, stash, worktree, audit, session-start, bash]
created: |
---

# CHG-2094-orphan-stash-visibility

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

#2094: `stash@{0}` (`On worktree/clear-river-0782: chg1495`) belongs to a
worktree removed on 2026-10-03. A stash lives in the shared repo, not in the
worktree that made it — so it survived, which is the saving half. The losing half
is that nothing can see it: `dispatch.py` reads agent cwds and remote refs, and a
stash is neither. `git gc` will not take it; nothing will ever report it either.

## What this adds

- **`scripts/check-orphan-stashes.sh`** — reports stashes whose subject names a
  worktree absent from `git worktree list --porcelain`, with their file lists.
  Always exits 0.
- **`scripts/session-start.sh`** — calls it beside the existing nested-worktree
  sweep, so an orphan is visible at the start of every session.
- **`tests/unit/check_orphan_stashes_control.py`** — 8 cases, each in its own
  scratch repo.

## Two things I had to fix to get this onto a branch

**Main moved under me mid-task.** I had uncommitted work on the #2076 branch and
could not switch — `git checkout` refuses a dirty tree, and `git stash` is
prohibited on this project. I copied the six files to scratch, restored the
tracked ones, switched to a fresh branch off `github/main`, and copied back.

The hazard in that copy-back: `tests/unit/Makefile` and `docs/changes/INDEX.md`
had both **changed on main in the meantime**, and my scratch copies were the
stale versions. Restoring them wholesale reverted someone else's work — the
`JNEG_*` block, `AUD_SRCS` linking the real `src/audio.c`, and **nine INDEX
rows**. The Makefile diff showed 27 deletions, which is what exposed it. I
restored both from `git` and re-applied only my own additions, so the final diff
is 31 insertions and 2 modified lines (the `run:` and `.PHONY` lists) and nothing
else. Worth stating plainly: a file copy is not a patch, and on a moving main it
silently reverts work that has nothing to do with the task.

**A pre-existing duplicate row was failing the doc gate.** `check-doc-index.py`
reports `CHG-2059-drop-dead-run-setup-start.md` twice, at lines 387 and 390 of
`github/main`, byte-identical. It is not mine and it is not caused by #2094, but
it turns the gate red for every PR in the fleet, so I removed the second row.
Recorded here so the deletion is not mistaken for an unrelated edit — it is one
line, and it was already broken.

## Report, never classify

The check deliberately stops at "needs a decision". Deciding whether an orphaned
stash is landed work, residue, or live work requires the per-file blob comparison
against the integration ref, and **reading the direction of that comparison is a
per-item judgement**. A stash that differs from main may simply be a branch main
has moved past — which is exactly what `stash@{0}` turned out to be. A sweep that
called one "lost" or "clean" would be guessing.

## Disposition of `stash@{0}` (`chg1495`): landed, residue, retained deliberately

Re-run on this branch, against `github/main`:

| File | Blob | Direction |
|---|---|---|
| `src/shake_math.c` | SAME | landed |
| `src/game_settings_load.c` | SAME | landed |
| `src/game_state.c` | DIFFERENT | main **ahead** |
| `tests/unit/test_shake.c` | DIFFERENT | main **ahead** |
| `docs/changes/INDEX.md` | DIFFERENT | main **ahead** |

- `src/game_state.c` — same value (`5,`) and same comment; the blob differs only
  because main reformatted the struct literal one-field-per-line after the commit
  landed, and widened the comment column.
- `tests/unit/test_shake.c` — every hunk is main having *gained* a `TOL(a,b)`
  relative-tolerance macro, a `g_fake_tick` fake RTC, and the #1480 comment. All
  additions to main that the stash predates.
- `docs/changes/INDEX.md` — **this one is not in #2094's list.** It also differs;
  the stash has one INDEX line that main's version has since reabsorbed. Worth
  naming: an inventory that lists only the files a reader expects is not an
  inventory.

`CHG-1495-screen-shake-default.md` is on `github/main`. **The substantive #1495
change landed; the stash is residue of a branch whose work shipped.** It is not
lost work.

**Not dropped, and that is the recommendation.** Dropping it is one command and
irreversible; the classification above is cheap to re-run. It stays until someone
says otherwise. Only one stash exists in this repo, and it is this one — so there
are no other orphaned subjects.

## The control found three real bugs

Every case here builds its own repository in a temp dir — real `git init`, real
worktrees, real stashes. No live worktree, stash, or agent is read.

| # | Case | Verdict |
|---|---|---|
| C1 | an orphaned stash is reported with its files | PASS |
| C2 | a repo with no stashes reports none | PASS |
| C3 | a **live** worktree's stash is NOT reported | PASS (caught a bug) |
| C4 | a plain-branch stash is NOT reported | PASS |
| C5 | case-folded branch match stays live | PASS (caught a bug) |
| C6 | two orphans are both reported and counted | PASS |
| C7 | finding an orphan never blocks (exit 0) | PASS |
| C8 | no bash-4-only builtin; bash 3.2 clean | PASS (caught a bug) |

### C3: the two sides disagreed on what a branch name is

`git worktree list --porcelain` prints `branch refs/heads/worktree/live-2`, so the
comparable value is `worktree/live-2`. My first version stripped a `worktree/`
prefix from the stash subject to compare bare names — so `live-2` was tested
against `worktree/live-2`, never matched, and **every live stash was reported as
an orphan**. The orphan in #2094 still printed, so it *looked* like it worked; the
noise was the only visible symptom.

Scope now comes from a separate predicate (`is_worktree_branch`) and the full
name is kept on both sides.

### C5: bash 3.2 case folding hid the orphan entirely

`${have,,}` is bash 4+; macOS ships bash 3.2. A bad substitution made the
membership test **false for every entry**, so `is_registered` returned "not
registered" for everything — and the check printed **`orphan stashes: none`**,
the exact false negative #2094 exists to prevent. Silent, and in the dangerous
direction. `tr` replaces it.

This is the second time this session a tool-version assumption produced a green
result with inverted meaning. Both are recorded here rather than quietly fixed.

### C8: the same class, `mapfile`

`mapfile` is bash 4+. Missing, it left `REGISTERED` empty — and an empty
`REGISTERED` makes *every* stash look orphaned. Caught on first run, replaced
with a `read` loop. The case now asserts no bash-4 construct appears in the
script's **code** (comments stripped first, since a comment that has to *name*
the forbidden construct would otherwise trip the check).

## Verification

- `bash scripts/check-orphan-stashes.sh` prints `stash@{0}` on this tree.
- The control's 8 cases pass; each owns a fixture repo.
- Run in a **clean detached worktree at `github/main`** with only the script
  copied in, it still reports `stash@{0}` — no dependency on this branch.
- The per-file blob comparison above is re-runnable: `shake_math.c` and
  `game_settings_load.c` still report SAME, so the landed verdict is reproducible
  rather than asserted.
- `scripts/session-start.sh` surfaces the orphan in its summary and still exits 0.

## Tasks

- [x] Add an orphan-stash check: entries whose worktree is absent, with file lists
- [x] The check reports, it does not classify
- [x] Record `stash@{0}`'s disposition: landed, residue, retained deliberately
- [x] Confirm no other stash has an orphaned subject (there is one stash; it is this)
- [x] Control owns its fixture; reads no live worktree, stash or agent
- [x] Verified in a clean detached worktree at `github/main`
- [x] Blob comparison re-run, so the verdict is reproducible
- [x] Wired into `session-start.sh`, `run` and `.PHONY`

## Context sync

- [x] No new document needed; `scripts/session-start.sh` is the audit this
      extends, and CHG-2094 is its record.

## Notes

Two additions to a script that does not exist elsewhere: the check is invoked
from `session-start.sh` rather than the pre-merge gate, because an orphan is a
fact about the working environment rather than a property of a change — a gate
that failed on it would block every PR in the fleet for a stash nobody owns.

## See Also

- [[docs/project/GIT_WORKFLOW.md|Git Workflow]]
- [[docs/changes/INDEX|Change Records]]
- [[HOME|Back to Home]]