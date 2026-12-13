---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2372-dispatch-ci-automation

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-16 |
| Last updated | 2026-10-16 |
| Owner | build agent |

## Context

Multi-agent waves expire mid-flight when a worker's 6h lease lapses while still running, and cold-clone CI on toolchain-less images fails in a way that reads exactly like a code failure. Both stall integration for environmental, not code, reasons.

## Approach

Renew live leases at dispatch pairing time (renew iff the same identity holds the lease, else claim; failures loud) and label toolchain-less cold-clone runs as environment-missing via the first-step env check. Reporting/renewal only: no lease-mechanics, CI-leniency, product, or merge-policy changes.

## Tasks

- Renew-vs-claim verb per dispatch pair with hermetic control coverage
- Cold-clone first step running the toolchain environment check
- Integration merge checklist and lease-discipline notes in the workflow docs

## Verification

- [x] Dispatcher control 8/8 plus existing dispatcher controls green
- [x] YAML parses; two-axis code review clean
- [ ] Local pre-merge-check green (change record + cppcheck baseline line updates in this commit)

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [x] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
