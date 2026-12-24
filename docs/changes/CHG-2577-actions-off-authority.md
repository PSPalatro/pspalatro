---
type: doc
status: done
area: project
tags: [ci, process, agents]
---

# CHG-2577-actions-off-authority

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-23 |
| Last updated | 2026-10-23 |
| Owner | build agent |

## Context

`gh api repos/scotthawes/PSP-latro/actions/permissions` returns
`{"enabled": false}`. The last run of any workflow was **2026-10-16**. A pull
request opened on 2026-10-22 reported `checks=0`, and none was ever going to
appear — but four places in the corpus said otherwise:

- `.github/workflows/ci.yml` — "Actions itself is NOT account-refused — the two
  lanes below run and pass on every PR (verified 2026-10-01 on #1974)."
- `docs/project/WORKFLOWS.md` (CI triggers) — "\`ci.yml\` runs on \`pull_request\` only".
- `docs/project/WORKFLOWS.md` (Integration merge checklist) — "report mergeability
  plus the four CI job conclusions" with `gh pr checks`.
- `AGENTS.md` — "a stale anchor is a number in CI rather than a silence".

The state had drifted under a comment nobody re-checked. This is the same shape as
the previous error in that same comment: an earlier revision claimed the account
refused Actions when it did not, and cost #1961 ten days of treating a real gate
failure as an external excuse. A comment asserting a remote state is a fact with an
expiry date.

An empty check list is the worst possible signal here: it is indistinguishable from
"checks have not started yet", so a reviewer waits, and a PR body says "awaiting CI"
indefinitely.


<!-- Why does this change need to happen? What problem does it solve? -->

## Approach

Decision (2026-10-23): **billing stays off, so Actions stays off.** The workflow
file is kept — it is the thing to re-enable later — but nothing claims it runs.

- `ci.yml` header now states the state, how to check it (`actions/permissions`), and
  the rule that replaces CI: the merge authority is `make landing-gate` on the
  branch and `make release-gate` for a PBP.
- `WORKFLOWS.md` CI-triggers section says Actions is disabled, when the last run
  was, and why it went unnoticed for a week.
- `WORKFLOWS.md` merge checklist asks for mergeability plus the local gate that
  judged the branch, and says explicitly that an empty check list is **nothing
  judged** — not pending, not green, not red.
- `AGENTS.md` gains the same sentence in the verification-gate section, where an
  agent reads it before deciding it is waiting for something.

No ADR: flipping `actions/permissions` is one API call, so this fails the
"hard to reverse" test an ADR is for. The durable part is the corpus telling the
truth, which is what this change does.

Trade-off, stated: with no CI, a branch merged without a local gate has no
server-side record of what was verified. The mitigation is not a document — it is
the gate output the agent has to cite.

## Tasks

- [x] `.github/workflows/ci.yml` — the real state, how to check it, what replaces it
- [x] `docs/project/WORKFLOWS.md` — CI triggers section says Actions is disabled
- [x] `docs/project/WORKFLOWS.md` — merge checklist asks for the local gate, not CI conclusions
- [x] `AGENTS.md` — "there is no CI; zero checks means nothing was judged"; stale-anchor sentence no longer says "in CI"

## Verification

- [x] `gh api repos/scotthawes/PSP-latro/actions/permissions` → `{"enabled": false}` (the fact this change records)
- [x] `gh pr checks 2574` → `no checks reported` (the symptom, reproduced)
- [x] `grep -rn "four CI job conclusions" docs/` → nothing left
- [x] `make check-docs` / `check-doc-index.py` → corpus ok
- [x] Build passes (`make clean && make`) — docs-only change, no source touched
- [x] Visual verification — not applicable, no UI change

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

If Actions is ever re-enabled, the comment in `ci.yml` is the first thing to
update, and the sentence in `AGENTS.md` is the second — otherwise this file becomes
the next comment that asserts a state nobody re-checked. The check that would have
caught it is one line: `gh api repos/<o>/<r>/actions/permissions | jq .enabled`.

Not in scope: whether the two lanes in `ci.yml` are the right lanes. They are
seconds-scale and toolchain-free by design (#1919); this change only stops the
corpus from claiming they run.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
