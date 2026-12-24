---
type: reference
status: done
area: tooling
---

# Issue Tracker — GitHub

**Reference** — GitHub issue tracker configuration for this repo, set up by
`/setup-matt-pocock-skills`.

Repo: `PSPalatro/pspalatro`

Issues and specs for this repo live as GitHub issues. Use the `gh` CLI for all operations.

## Conventions

- **Create an issue**: `gh issue create -R PSPalatro/pspalatro --title "..." --body "..."`. Use a
  heredoc for multi-line bodies.
- **Read an issue**: `gh issue view N -R PSPalatro/pspalatro --json number,title,body,labels,comments`.
- **List issues**: `gh issue list -R PSPalatro/pspalatro --state open --label <label> --json
  number,title,body,labels`.
- **Comment**: `gh issue comment N -R PSPalatro/pspalatro --body "..."`.
- **Apply / remove labels**: `gh issue edit N -R PSPalatro/pspalatro --add-label "..."
  --remove-label "..."`.
- **Close**: `gh issue comment N -R PSPalatro/pspalatro --body "..."`, then `gh issue close N`.
  `gh issue close --comment` on an already-closed issue drops the comment and still exits 0.
- **Make an issue a sub-issue of a parent**: `gh issue edit <parent> -R PSPalatro/pspalatro
  --add-sub-issue <child>` (`gh` 2.94+). Older `gh`, or when the flag is unavailable: the
  `gh api` recipe below.
- **Blocking**: GitHub's **native issue dependencies** are canonical. `gh issue edit <child>
  -R PSPalatro/pspalatro --add-blocked-by <blocker>`, or the `gh api` recipe below. A ticket is
  unblocked when every blocker is closed.
- **Count open blockers**: `gh api repos/PSPalatro/pspalatro/issues/N
  --jq .issue_dependencies_summary.blocked_by` (open only; 0 means startable).

Name the repository with `-R` in every command. In a fork or a clone with several remotes `gh`
resolves the *parent* project rather than this one, and a bare `#N` then points at an issue that
does not exist here.

## Vocabulary (triage labels)

The five canonical triage roles map onto this tracker's label strings; the mapping is in
[`triage-labels.md`](triage-labels.md). Every triaged issue carries exactly one category label
(`bug`/`enhancement`) and one state label. Conflicting state roles are flagged to the maintainer
rather than auto-fixed.

## Pull requests as a triage surface

**PRs as a request surface: no.**

`external` = a pull request whose author is NOT `scotthawes` (the repo owner). Internal PRs are
out of scope for triage *discovery*. An explicitly named PR is always triaged regardless of
author (it is not filtered by the external test).

## Operations

`gh` exposes these as first-class commands:

- View issue: `gh issue view N -R PSPalatro/pspalatro --json number,title,body,comments,labels,state`
- Create issue: `gh issue create -R PSPalatro/pspalatro --title ... --body ... --label ...`
- Comment: `gh issue comment N -R PSPalatro/pspalatro --body ...`
- Close: `gh issue close N -R PSPalatro/pspalatro` ; reopen: `gh issue reopen N -R PSPalatro/pspalatro`
- List by label: `gh issue list -R PSPalatro/pspalatro --label <label> ...`

Sub-issues and blocking relationships have **no** `gh` subcommand in `gh` 2.101; use `gh api`:

- List sub-issues of #N:
  `gh api repos/PSPalatro/pspalatro/issues/N/sub_issues`
- Resolve an issue's **numeric REST id**:
  `gh api repos/PSPalatro/pspalatro/issues/N --jq .id`
  (NOT the issue #N, and NOT the GraphQL node id `I_kwD…` that
  `gh issue view --json id` returns — the sub-issue/dependency endpoints reject
  the node id with HTTP 422 "not of type integer"). All write-calls below take
  this numeric database id.
- Add a sub-issue (prefix changed; use -F typed field):
  `gh api repos/PSPalatro/pspalatro/issues/N/sub_issues -X POST -F sub_issue_id=<child-db-id>`
- List what blocks #N: `gh api repos/PSPalatro/pspalatro/issues/N/dependencies/blocked_by`
- List what #N blocks: `gh api repos/PSPalatro/pspalatro/issues/N/dependencies/blocking`
  `gh api repos/PSPalatro/pspalatro/issues/N/dependencies/blocked_by -X POST -F issue_id=<blocker-db-id>`
- Remove a blocker: `gh api repos/PSPalatro/pspalatro/issues/N/dependencies/blocked_by/<blocker-id> -X DELETE`

Those endpoints return arrays (empty `[]` when none). If a call returns a 404, the endpoints may
have moved; probe with `gh api repos/PSPalatro/pspalatro/issues/N --include` and retry against
the path the response nominates. Use numeric ids for cross-issue references.

Bare `#N` resolves against this repo by default.

## Wayfinding operations

- The map is one issue labelled `wayfinder:map`; its tickets are its sub-issues.
- Ticket label: exactly one of `wayfinder:research|prototype|grilling|task`, plus `wayfinder:map`
  on the parent. Wayfinder issues never carry triage labels (no `ready-for-agent`).
- Child->parent comes from the sub-issue relationship, not a body field. A
  sub-issue has **exactly one parent**; attach children with the numeric REST id
  above (a GraphQL node id is rejected).
- Frontier query: open sub-issues of the map with empty `dependencies/blocked_by` and no
  assignee.
- Blocking uses the native GitHub dependency relationship only (see Operations above).

## When a skill says "publish to the issue tracker"

Create a GitHub issue. When it says "fetch the relevant ticket", read the issue.

## Tracker provenance

Active account: scotthawes.
- gh version: 2.101.0 (2026-09-15)
