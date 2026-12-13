---
type: doc
status: done
area: project
tags: [chg, tooling]
---

# CHG-2095-branch-audit-signal

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-11 |
| Last updated | 2026-10-11 |
| Owner | build agent |

## Context

Two corrections, both measured.

**Step 0c is already non-blocking.** `pre-merge-check.sh` wraps the call in
`if ...; then pass; else echo "⚠ Unmerged branches found"; fi` — the non-zero exit is
swallowed. The issue's own title describes behaviour already implemented.

**The remaining defect is the output.** The per-branch enumeration printed ~794 lines
for a finding of "0 branches ahead", in a 6,924-line gate log.

## Approach

Collect the unmerged branches, print a summary by default, and put the detail behind
`--verbose`:

```
794 remote branch(es) hold commits not in main, 1388 commits in total.
This is not a work list: the audit in docs/audit/branch-reclamation-2026-10-11.md
found every branch holding unpushed commits to be already landed. Re-run with
--verbose for the per-branch list.
```

Nothing is hidden — the count, the total commits and the location of the interpretation
are all on screen. Exit codes are unchanged (0 all merged / 1 unmerged / 2 unmeasurable).

bash 3.2 caveat: every array read uses `${arr[@]+"${arr[@]}"}`, because macOS bash 3.2
expands an empty array as unset under `set -u` — the fix #2115 made for `qa_case.sh`.

## Not done

The gate still counts branches, not work. Making it ask "which branches are ahead" is a
bigger change and is left open.

## Verification

- [x] `scripts/check-unmerged-branches.sh github main` — 8 lines, exit 1
- [x] `... --verbose` — all 794 per-branch entries, exit 1
- [x] `bash -n` and `shellcheck` clean
- [x] `make pre-merge-check` — log 6924 → 3997 lines, 794 enumeration lines gone,
      step 0c still a ⚠ and the only ❌ is `check-chg-record.sh` on a branch with no
      commits of its own (correct)

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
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
