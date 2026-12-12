---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2624-scaffold-portable

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-11-29 |
| Last updated | 2026-11-29 |
| Owner | build agent |

## Context

Merging #2621 landed `check-docs-portable` as a hard gate and `main` went red in the same minute:
`CHG-2616-asset-derivation.md` and its row carried an agent handle (the hermes agent's, written by the scaffold). Those records were scaffolded by
`scripts/workflow/chg-new.sh` **after** the scrub branch was cut, and line 72 defaulted the Owner field
to that handle.

The blast radius is every future branch: a change record is mandatory, so the scaffolder was writing a
token the new gate refuses. A guard that fails for the tooling's reason is the #2490 shape — the
natural response is to bypass the gate, and then all gates are optional.

## Approach

- The scaffold default becomes a role word the rule accepts (`build agent`), so a record is portable
  by default. `CHG_OWNER` still overrides it.
- The two records that landed with the handle are rewritten by `tools/scrub_docs.py`, not by hand.
- **The lint stays strict.** The defect is the scaffold, not the rule; loosening the rule to accept
  handles would re-open the exposure #2611 closed.

## Tasks

- Change the `chg-new.sh` default from the hermes agent handle to `build agent`.
- Rewrite `CHG-2616-asset-derivation.md` and its row.
- Re-run the corpus check and the lint; confirm the newly scaffolded record is clean.

## Verification

- [x] `python3 tools/scrub_docs.py --check` → 797 files scanned, 0 changed
- [x] `make check-docs-portable` → ok
- [x] `make edit-gate` → verdict ok (docs and tooling only; no source touched)
- [ ] Landing gate not run: no file under `src/` changed, so no screen can move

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

Found by the merge itself rather than by review: the gate was correct on day one and the scaffolder
disagreed with it. A regression test for the scaffold default was considered and skipped — the lint
already refuses a bad record at commit time, so a second check would duplicate it. If the default ever
changes again, the first branch to add a record will say so, loudly.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
