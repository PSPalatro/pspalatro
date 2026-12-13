---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2614-public-tracker

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-02 |
| Last updated | 2026-12-02 |
| Owner | build agent |

## Context

#2614 asks how triage stays private while development is public. The analysis on
`research/two-trackers` (branch `research/two-trackers`, §5) drafted the public tracker document and
named the failure that makes drafting it by hand wrong: the private tracker's mechanisms assume the
reader can push a ref and label an issue. A stranger can do neither, and the private
`CONTRIBUTING.md` already tells one to run a claim command that cannot arbitrate anything.

This branch turns that analysis into the artefacts the decision will need, and refuses to redo the
analysis: the drafted document, a maintainer migration checklist, and a check for the part that is
mechanically testable. Nothing here changes the private tracker's configuration, labels or settings,
and nothing is built on until #2606's decision lands.

## Approach

- **`docs/public/issue-tracker.md`** — the public repo's tracker document, from §5 with three
  corrections: the `external` rule no longer names a `MAINTAINERS.md` the public repo does not have;
  the "removed on purpose" section is gone (a stranger cannot tell a prohibition from an
  instruction, and the copy that matters is the one that leaves this repository); and a response
  cadence is stated, because #2614's counter-argument turns on `needs-triage` reading as "not yet
  looked at" rather than "planned". Marked **Proposed** with a delete-on-ship paragraph, so the body
  stays copyable and its status is honest here.
- **`docs/public/tracker-migration.md`** — the maintainer checklist: selection test, label set
  (without the two malformed labels), inventory and copy commands, what stays private, the lease
  claim's two failure modes and the comment that replaces it, and post-move verification.
- **`scripts/check-public-tracker.py`** — refuses a private-only operation by concept as well as
  by name, a session id (via the #2611 scrubber, so the two cannot disagree), any repo flag in any
  form `gh` accepts that is not the public repo, a `gh issue`/`gh pr` command that names no repo at
  all, the private slug in prose, `github/main` and the bare `github` remote, and a document that
  never names the public slug. `--selftest` asserts **which rule fires** for each fixture and
  requires every rule to be expected by one, so a masked or dead rule fails the suite rather than
  hiding behind another. Wired into `make check-docs` behind its own selftest, and to
  `make check-public-tracker` alone.
- **`scripts/check-doc-index.py`** — one ABSENT entry for `.github/ISSUE_TEMPLATE/config.yml`, which the
  checklist tells the maintainer to create in the *public* repo at the move. It is named by the
  checklist as work to do, and the naming line says it is not committed.

## Tasks

- [x] Draft the public tracker document with the private-only operations removed
- [x] Restate the external-PR rule without assuming a `MAINTAINERS.md`
- [x] Express the claim as a comment, and state the response cadence
- [x] Write the migration checklist with the exact `gh` commands
- [x] Record the fork `issue-lease claim` no-op and the false block, and what replaces it
- [x] Write the mechanical check and its selftest; wire both into `make check-docs`
- [x] Index both documents in `docs/README.md` under Proposed
- [x] Prove the check refuses a private slug, a lease, a `github/main` and a session id
- [x] Review #2647: the selftest asserts the rule that fires, not that something fired
- [x] Review #2647: `-R=`, `--repo`, quoted and bare invocations refused
- [x] Review #2647: the claim comment moved out of the maintainer-only list
- [x] Review #2647: the check's retirement ordered before the post-move verification

## Verification

- [x] `make check-docs` — corpus reachable/marked/linked, portable, and the public tracker clean
  (the check's selftest: 28/28 verdicts as expected, 15/15 rules covered)
- [x] `python3 scripts/check-public-tracker.py` — ok on `docs/public/issue-tracker.md`
- [x] `make edit-gate` — build ok (the Makefile changed, so it built), 0 suites selected; no
  emulator, as ADR-0005 intends
- [x] `bash scripts/check-chg-record.sh` — record, H1 and index row agree
- [x] **Dead-rule experiment A** — both wrong-repo conditions replaced with `if False:`:
  `22/29 verdicts as expected, 14/15 rules covered`, rc **1**; the six wrong-repo fixtures and
  the coverage line name the dead rule
- [x] **Dead-rule experiment B** — the lease rule never consulted: `26/29 verdicts as expected,
  14/15 rules covered`, rc **1**; both lease fixtures and the coverage line fail
- [x] Both experiments restored the script byte-identical (sha256 compared before/after)

No full suite and no `check-phase`: the diff touches no C, no test source and no golden. The
emulator surfaces belong to `make landing-gate`, which this docs-only change does not move.

## Context sync

- [x] No — this adds two proposed documents and one docs check; no existing context file's facts
  change. `docs/README.md` is updated because a document that is not indexed does not exist.

## Notes

- **Review #2647, blocker 1 was real.** The first selftest asserted `bool(findings)`; the reviewer
  disabled both wrong-repo rules and still got 17/17, because the wrong-repo fixtures carried the
  private slug and the private-slug rule refused them. Every fixture now names the rule it must
  fire (`expected wrong-repo`), the wrong-repo fixtures use `otherorg/repo` so nothing can mask
  them, and every rule must be expected by a fixture — so a rule that stops firing drops a verdict
  *and* the coverage count.
- **Review #2647, blocker 2 was real.** Ten flag and concept forms passed before: `-R=`,
  `--repo`, `--repo=`, quoted `-R`, bare `gh issue`, bare `lease`, `claims/12`, `pre-flight`
  without the suffix, bare lowercase `github`, `PSP latro`, `session-abc12345`. All fire now; the
  rule name for each was measured with `--target` on mutated copies.
- **The bare-command rule is the one that mattered.** Nothing previously required the public slug,
  only rejected a wrong one, so `gh issue view N` — which 404s in a stranger's fork — passed. The
  document now states the claim command with `-R`, in the anyone-can-do list.
- **Review #2647, document defects.** `Comment` moved from "Maintainer-only (write)" to the
  anyone list with the claim command; contributor scope corrected to "an issue you did not open";
  `needs-triage` caveated to web-created issues; handoff/abandonment added to the patch steps.
  The public document no longer says "there are no leases" — the rule refuses the concept, and a
  stranger never saw one. The denial lives here instead: the lease is not ported, because porting
  it would make the false block (exit 1 reads as "already claimed") permanent in public.
- **Review #2647, ordering.** §0.5 now runs `make check-public-tracker` before the draft moves,
  §0.6 retires the script, its two `make check-docs` lines and the `config.yml` ABSENT entry in
  the same commit, and §7 no longer contains the check. The exit-2 message names §0 so a moved
  target reads as "retire me", not "retarget me". `check-docs` fails closed on a missing target on
  purpose: pointing it at an empty file would turn the gate into the vacuity it exists to refuse.
- **Review #2647, private slug.** Deliberate in `tracker-migration.md:41`: it is maintainer-facing,
  it does not publish, and `check-docs-portable` cannot see a repo slug. That is now stated in the
  document itself, with the export's path guard (#2609) named as the enforcement and deletion in
  §0.5 as the in-tree one. The **script** no longer carries the slug: its fixtures use
  `otherorg/repo`, and the private-slug fixture is assembled from parts (`"PSP" + "-" + "latro"`)
  because the script ships if the tree is copied.
- The public slug is `scotthawes/PSPalatro` (the rename #2606 fixes), so every command in the
  public document is already correct for the repo the move creates.
- Follow-ups the decision owns, not this branch: enabling issues, creating the label set and the
  templates, and whether the private tracker stays the queue.
- The checklist does **not** publish: it names both slugs, and #2611's scrub removes local paths
  and session ids but not a repo slug, so the move has to delete it from the public tree. The
  public document says `docs/public/` does not publish as a directory and is moved, not copied.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
