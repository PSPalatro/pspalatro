---
type: doc
status: done
area: project
tags: [branch-reclamation, citation, 2451, 2433]
---

# CHG-3021-citation-amend-issue-2000

Issue: https://github.com/scotthawes/psp-latro/issues/3021

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

After the #2433 survey prunes, one ref remained held by the citation guard:
the archived fixture branch. It is the last ref for a commit that was cited in
the rehearsal table of `CHG-2433-prune-stale-refs.md` and in the residual notes
of `CHG-2451-prune-residue.md`.

The commit is patch-identical to `acfdc1fb` on main (`git cherry` reports `-`,
and both commits' stable patch-id is `de426f7b7d6426f93992b0e08e521ae7c63cc3f1`). #2451 explicitly allows "amend
the citation, or keep", and #2444 set the precedent for editing a historical
citation when the branch is dropped.

## Approach

Replace the literal branch-tip sha in the three citation sites with the landed
counterpart `acfdc1fb` (or a description of the fixture), so the historical row
stays true about the rehearsal while no longer dangling on an unreachable sha.
The ref itself is pruned in a separate follow-up record after this citation
amendment is on main and the guarded dry-run can pass.

## Tasks

- [x] Verified the tip patch-id equals `acfdc1fb` on main.
- [x] Amended the citation rows in CHG-2433 and CHG-2451-prune-residue.
- [x] Ran doc/citation checks.

## Verification

- [x] `git cherry origin/main origin/archive/agent-<id>/issue-2000`: `-`.
- [x] `git show <tip> | git patch-id --stable` equals `git show acfdc1fb | git patch-id --stable`.
- [x] A grep for the branch-tip sha over `docs scripts tests src` returns nothing on the branch.
- [x] `python3 scripts/check-doc-index.py`, `bash scripts/check-context.sh`,
      `python3 scripts/check-docs-portable.py`, `bash scripts/check-chg-record.sh`.
- [x] `make edit-gate` and landing gate (`--no-pixels`) before handoff.

## Context sync

- [x] Yes — historical citation rows updated to cite the landed counterpart;
      no source/ownership change.

## Notes

The follow-up prune is tracked on #2451 / the next issue and will cite this
change record.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
