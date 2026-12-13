---
type: reference
status: proposed
area: tooling
---

# Issue Tracker — GitHub

**Proposed** — the tracker document the public repository would carry, drafted for #2614. It
does not govern this repository: the tracker configuration in force here is
[`issue-tracker.md`](../agents/issue-tracker.md). When the decision lands, this file is **moved**
to the public repo's `docs/issue-tracker.md` — a path absent from this tree — where it replaces
the private document, it is not copied beside
it, and `docs/public/` does not publish as a directory. At that point the marker above becomes
`**Reference**`, `status` becomes `done`, and this paragraph is deleted. Until then, nothing should
be built on it.

GitHub issue tracker configuration for the public repository `scotthawes/PSPalatro`.

## Who can do what

Two roles, and the difference is permissions, not trust:

- **Maintainer** — has write/triage. Labels issues, assigns, edits sub-issue and blocking
  edges, closes as fixed.
- **Contributor** — everyone else, including you. You can open an issue, comment on any issue,
  and open a pull request from a fork. You **cannot** add a label, assign anyone, or close an
  issue you did not open. Nothing in this document asks you to.

## Vocabulary (triage labels)

- bug -> `bug`
- enhancement -> `enhancement`
- needs-triage -> `needs-triage` (every issue opened through the web form arrives here, set
  by the template)
- needs-info -> `needs-info`
- ready-for-agent -> `ready-for-agent`
- ready-for-human -> `ready-for-human`
- wontfix -> `wontfix`

A maintainer gives each triaged issue exactly one category label and one state label.
Contributors do not need to label anything: the issue templates apply `needs-triage` on
creation, which is the only label a contributor can cause to exist.

`needs-triage` means exactly that — **not yet looked at**, not planned, not promised. Issues are
triaged when the maintainer next runs a triage pass; there is no per-issue response time.

## If you are reporting a bug

1. Open an issue with the **Bug report** template and fill in the environment section. Say
   whether you built the game yourself or are reading the code.
2. **Do not** attach any file derived from Balatro — no `.love` archive, no extracted Lua, no
   sprite, no screenshot of the running game. `CONTRIBUTING.md` §Copyrighted assets is the
   standing policy, and a violation is what got this project taken down before.
3. If the maintainer asks for a build log or a captured frame, they are asking for evidence
   from *your* machine. If you do not own the game you cannot produce it — say so, and the
   maintainer will gate the change on theirs.

## If you want to send a patch

1. Fork, then branch from your fork's `main` — the branch your clone's `origin/main` points
   at. (Your fork is the only remote a fresh clone has.)
2. Keep the change small and cite the issue number in the PR title.
3. Run what you can: `make edit-gate` needs the PSP toolchain, `make -C tests/unit` builds the
   host suites from the tree alone, and `make landing-gate` needs PPSSPP plus your own copy of
   the game. If you cannot run a gate, say which one and why in the PR body rather than leaving
   the checkbox silently unticked.
4. Say in the PR body that you are working on it, and say it in the issue too. **That comment is
   the claim**, and it is the whole of it: nothing else is required of you, and no label you can
   see decides it. The maintainer adds `in-progress` once they have seen your comment.
5. If you stop working on it, say so in the issue as well. The maintainer moves the label back,
   and the next person can pick it up without asking whether you are still there.
6. External PRs are reviewed in the order they arrive, against the same gates the maintainer
   runs locally. A green check list is not the merge authority here — see
   `docs/project/WORKFLOWS.md` §Integration merge checklist.

## External PR rule

`external` = a pull request whose author is not the repository owner and is not a member of the
repository's write-access team. Internal PRs are out of scope for triage *discovery*. An
explicitly named PR is always triaged regardless of author.

## Operations

Anyone signed in with any GitHub account can do these. No permission is needed for any of them:

- View issue: `gh issue view N -R scotthawes/PSPalatro --json number,title,body,comments,labels,state`
- List by label: `gh issue list -R scotthawes/PSPalatro --label <label>`
- **Claim an issue by commenting on it:**
  `gh issue comment N -R scotthawes/PSPalatro --body "I'm taking this."` — or type it in the
  comment box on the issue. That comment is the claim; see *If you want to send a patch*.
- **Say you have stopped by commenting again.** The maintainer then removes `in-progress`.

Maintainer-only (write):

- Create issue: `gh issue create -R scotthawes/PSPalatro --title ... --body ... --label ...`
- Label: `gh issue edit N -R scotthawes/PSPalatro --add-label <label>`
- Close: `gh issue close N -R scotthawes/PSPalatro` ; reopen: `gh issue reopen N -R scotthawes/PSPalatro`

Sub-issues and blocking relationships have **no** `gh` subcommand in `gh` 2.101 (the version this
was written against); use `gh api`:

- List sub-issues of #N: `gh api repos/scotthawes/PSPalatro/issues/N/sub_issues`
- Resolve an issue's database id: `gh issue view N -R scotthawes/PSPalatro --json id -q .id`
  (large number, NOT the issue #N). All write-calls below take this database id.
- Add a sub-issue: `gh api repos/scotthawes/PSPalatro/issues/N/sub_issues -X POST -F sub_issue_id=<child-db-id>`
- List what blocks #N: `gh api repos/scotthawes/PSPalatro/issues/N/dependencies/blocked_by`
- List what #N blocks: `gh api repos/scotthawes/PSPalatro/issues/N/dependencies/blocking`
- Add a blocker: `gh api repos/scotthawes/PSPalatro/issues/N/dependencies/blocked_by -X POST -F issue_id=<blocker-db-id>`
- Remove a blocker: `gh api repos/scotthawes/PSPalatro/issues/N/dependencies/blocked_by/<blocker-id> -X DELETE`

Those endpoints return arrays (empty `[]` when none). Use numeric database ids, not issue
numbers, for cross-issue references.

## Wayfinding operations

Maps are issues in this repository.

- The map is one issue labelled `wayfinder:map`; its tickets are its sub-issues.
- Ticket label: exactly one of `wayfinder:research|prototype|grilling|task`. Wayfinder issues
  never carry triage labels.
- Child->parent comes from the sub-issue relationship, not a body field.
- Frontier: open sub-issues of the map with empty `dependencies/blocked_by` and no assignee.
- Shaping a map — adding a ticket, adding a blocker — needs write access, so it is a maintainer
  action. If you want to propose a ticket, comment on the map.
