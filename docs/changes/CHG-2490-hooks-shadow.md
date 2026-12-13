---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2490-hooks-shadow

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-20 |
| Last updated | 2026-10-20 |
| Owner | build agent |

## Context

A global `core.hooksPath = ~/.config/git/hooks` shadowed this repo's `.githooks/`, so
**every** pre-commit guard in the clone was inert: conflict markers, the CHG record check,
the doc-index check, the manifest check. Six conflict markers reached a pushed branch as a
result, and nothing anywhere said the lane was not running.

`scripts/install-hooks.sh` already fixed a clone. What was missing was anything making the
shadowing *visible* — a clone could look guarded while running someone else's hooks, or
none at all.

## Approach

One check, `scripts/check-hooks-path.sh`, reading the effective `core.hooksPath` and
comparing it to the repo's `.githooks`.

- **Unset is a finding, not a pass.** Git falls back to its own built-in hooks directory, which does not carry
  this repo's guards; treating "unset" as "default is fine" would pass exactly the clones
  that need the warning.
- **Compare paths, not spellings.** A relative `.githooks` and an absolute
  `<repo>/.githooks` are the same answer. Both are resolved physically first — on macOS
  `$TMPDIR` is a symlink, and the fixture caught the first version calling one directory a
  shadow of itself because `/var/...` and `/private/var/...` differ as strings.
- **Read-only.** It never runs `git config` and never installs; the warning names
  `bash scripts/install-hooks.sh` instead.
- **In the gate it is `findings`, not `could-not-audit`** — the guards exist and are
  readable, they are simply not wired. The mapping is data in `scripts/lib/verdict.sh`,
  and the gate step sits beside the free-space guard (0a-2) because both ask whether the
  environment can be trusted before the build starts.

## Tasks

- [x] `scripts/check-hooks-path.sh` — `--repo`, `--quiet`; rc 0 wired · 1 shadowed/unset · 2 unknown
- [x] `check-hooks-path` in `scripts/lib/verdict.sh` (rc 1 → findings)
- [x] `check-hooks-path` target in the root Makefile
- [x] Gate step 0a-2, mapped through `gate_step`
- [x] `tests/unit/check_hooks_path.sh` — unset, relative, absolute, shadow, read-only,
      non-repository, and the findings mapping
- [x] `tests/unit/Makefile` rule so `make test` derives the target
- [x] `docs/project/GIT_WORKFLOW.md` section

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification — not applicable (no rendering change)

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

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
