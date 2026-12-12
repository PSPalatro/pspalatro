---
type: change
status: archived
area: project
tags: [chg, status,page]
created: |
---

# CHG-1556-status-page

| Field | Value |
|-------|-------|
| Created | 2026-09-18 |
| Last updated | 2026-09-18 |
| Owner | build agent |

## Context

The question "where does this project actually stand, and is any of this incremental work worth
anything?" could not be answered from the repository. The material existed in five places that do
not reconcile with each other:

- `docs/roadmaps/v1.5.md` — a plan of 34 stories that still reads as live work although **all 34 are
  closed**;
- `docs/roadmaps/v1.6.md` — a research round of 17 findings, **16 closed**, whose header still says
  "Research only — nothing here is implemented yet";
- `docs/feature-parity.md` — a content audit whose verdict line is a sentence a reader has to trust;
- `docs/design/animation-coverage-2026-09-15.md` — a coverage audit that counts **wiring**;
- #1482 — a tracking issue that is the only place the animation front's real state is written down,
  because it is a tracking issue, not a page anyone opens to ask "how are we doing?".

The cost of that is not cosmetic. A reader — including a future session, and including the
maintainer at 03:00 — cannot tell "29/33 rows wired" from "it looks right", and that gap is exactly
where the open complaints live. The two most recent lessons in this repository are the same lesson:
#1534 was a claim that a golden was "49% wrong for forty commits" and it was an artifact of the
capture command, and #1550 was a checker that had been silent for a whole class of defect. A claim
about state is only worth what the evidence behind it is worth, and there was nowhere that saying
so was written down.

## Approach

One page, at a path a reader reaches from the docs index:

- **`docs/STATUS.md`** — where the port stands, what is left, the animation front's plan and its
  three structural slow-downs, the recommended next steps with each item's free/blocked state, and
  the standing operational facts a new reader would otherwise re-derive (the CI ruling, the version
  being a commit count, how claiming works, what counts as landed, what counts as evidence).
- **An appendix carrying the method** — the commands behind every figure, so each claim is
  checkable rather than trusted.
- **A pointer discipline** — the page names the document that owns each subject (parity, motion
  coverage, the motion spec, QA policy, hardware) instead of restating it.

The two verdicts the page exists to make legible:

1. Content is done and the release is not: 34/34 and 16/17 roadmap stories closed, no verified
   parity gaps, 15 open issues.
2. The part a player notices is the part with the weakest evidence. The coverage audit counts call
   sites, not feel; the gate compares **one frame per screen** at `frame == 120`, so motion is
   invisible to it; and the host cannot measure animation cost at all, because a software
   rasteriser does not pay for fill — a scoring burst measured 2.527 ms against 2.592 ms for idle
   frames (#1509). The only instrument for cost and smoothness is a real-hardware run (#1063),
   which is why that item is load-bearing for this front rather than a checkbox.

## Tasks

- [x] Write `docs/STATUS.md` (one page + method appendix).
- [x] Link it from `docs/README.md` so it is reachable from the tree, not only by knowing the path.
- [x] Record it in `docs/changes/INDEX.md`.
- [x] Keep every figure reproducible: no number appears without its command in the appendix.

## Verification

- Every figure in the page was produced by the command listed beside it in the appendix, run
  against `github/main` at `4c546a60`; the roadmap burn-down joins the story ids extracted from each
  roadmap table against `gh issue list --state all`.
- The page's own claims about the three slow-downs are quotes or measurements from the sources it
  names: the coverage audit's method sentence, `src/main.c:661` for the capture frame, #1509's
  measured milliseconds, #1521's `blend_px` figures.
- `make pre-merge-check` (docs-only diff: the C, format and semgrep steps report no staged change;
  the record and context gates run).
- `check-context.sh` **caught a real error in the first draft**: the appendix's line-count command
  excluded the retired `src/` generated tree by name, and the checker flags references to retired
  paths. The page now excludes that directory by its bare name. The first draft of a status page
  describing the repo was itself out of date about the repo.
- Docs-only change: no source, no assets, no golden frames — nothing in this change can move a
  frame, so no sweep is claimed.

## Context sync

- `docs/README.md` — contents list gains the status page.
- `docs/changes/INDEX.md` — one row.
- Nothing else points at the new page, and the page points at the documents that own each subject.
- This change deliberately does **not** annotate `v1.5`/`v1.6` roadmaps or retire the superseded
  animation audit: `docs/visual-animation-audit.md` already carries a `SUPERSEDED for motion`
  banner, and rewriting plan documents is a separate decision with its own owners.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
