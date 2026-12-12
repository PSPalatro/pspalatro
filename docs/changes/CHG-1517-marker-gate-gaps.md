---
type: change
status: archived
area: project
tags: [chg, marker,gate,gaps]
created: 
---

# CHG-1517-marker-gate-gaps

## Context

#1502 landed a conflict-marker gate (PR #1505). Review of that checker against
the reproduction steps in #1517 found two gaps, each reproduced in a throwaway
repository before any change was written:

- Both `git grep` invocations suppressed stderr and converted every failure to
  a no-match result, so running the script outside a Git repository reported a
  clean verdict (exit 0) instead of a Git error.
- The guard searched only the index and the working tree. After committing a
  conflict and staging a clean repair, the checker reported clean while
  `git show HEAD:doc.md` still carried both markers — the pre-push subject was
  not covered.

## Change

- `scripts/check-conflict-markers.sh`: strict usage; the default mode (index +
  working tree, used by the pre-commit lane) is unchanged, and `--head` checks
  the committed snapshot independently of staged repairs. Git's "no matches"
  exit stays silent success; every other Git failure is reported and exits 2,
  and an invalid/unborn invocation cannot read as clean.
- `scripts/pre-merge-check.sh` step 0g now runs both `--head` (committed tree)
  and the existing index/working-tree check.
- CI's Unit Tests (Host) job runs `--head` before building, so rebases that
  bypass local hooks cannot land docs/data markers.
- `tests/unit/check_conflict_markers.sh`: 17 scratch-repo cases against the
  shipped script — both markers independently with file:line diagnostics,
  exact-width and Markdown `=======` exclusions, untracked/ignored/binary
  content, unborn HEAD, a staged repair of a bad HEAD (committable, while
  `--head` still fails), a corrupt index, and use outside any repository.
- `tests/unit/check_hook_fast_lane.sh` pins the wiring: gate `--head`, CI
  `--head`, and the pre-commit lane must not gain `--head`.

## Verification

| check | result |
|---|---|
| `make -C tests/unit check-conflict-markers` | OK (17 cases) |
| `bash tests/unit/check_hook_fast_lane.sh` | OK, wiring pinned |
| `bash -n` on touched shell files, `git diff --check` | clean |
| Host suite | recorded in the PR |

## Context sync

- [x] `docs/project/WORKFLOWS.md` — `--head` scope, CI placement, exit-2 rule, test command

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
