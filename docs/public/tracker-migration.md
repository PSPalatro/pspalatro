---
type: doc
status: proposed
area: tooling
---

# Tracker migration — the private queue to the public intake

**Proposed** — the maintainer's checklist for #2614: which open issues move to the public
tracker, what stays, and the claim command that cannot survive the move. The intake decision is
#2606's; the analysis behind this list is `research/two-trackers.md` on branch
`research/two-trackers` (§1.1 for the lease, §3 for the intakes, §6 for the recommendation).
Nothing here is run until that decision lands, and nothing public happens before the licence
memo (#2615).

The recommendation this checklist executes: **public issues open, a template-applied
`needs-triage`, and the claim is a comment**. The private tracker stays the queue; the public
tracker is the intake. A public issue is a report, not a commitment.

**This document does not publish.** It names both repositories and the private tracker's
mechanisms, and #2611's scrub removes local paths and session ids but **not a repo slug** —
`make check-docs-portable` cannot catch the slug below, so the deletion in step 5 is the only
enforcement inside the tree. The export must carry `docs/public/tracker-migration.md` in its
path guard (#2609) so a hand-missed deletion is refused at the move rather than published. The
proposal whose status this file shares is [`issue-tracker.md`](issue-tracker.md).

## 0. Order of operations

1. The public repository exists, named `PSPalatro`, and its licence position is settled (#2615).
2. Create the label set **before** copying any issue (§2) — `gh issue create --label` fails on a
   label that does not exist.
3. Copy the issue templates into the public repo's `.github/ISSUE_TEMPLATE/`, and give each a
   `labels: needs-triage` line — none of the three has that frontmatter today. Drop the
   `Balatro V0.11/` link from `feature_request.md`: it names a game-asset path, which §1's third
   test forbids in anything that moves. Then create `.github/ISSUE_TEMPLATE/config.yml` (absent
   today) with blank issues off. Together those make a **web**-created issue arrive
   triaged-by-state without the reporter having permission to label it. An issue created by
   `gh issue create` does **not** get the template label: pass `--label needs-triage` yourself.
4. Copy the selected issues (§4).
5. Run `make check-public-tracker` (it must be green before the draft moves), then move
   `docs/public/issue-tracker.md` to the public repository's tracker document at
   `docs/issue-tracker.md` (a path absent from this tree), **replacing** the private
   one, and delete `docs/public/tracker-migration.md` — this file — from the public tree. Point
   `CONTRIBUTING.md`, `SUPPORT.md` and `SECURITY.md` at the public tracker in the same commit.
6. **Retire this check with the move.** `scripts/check-public-tracker.py` judges a draft that
   exists only in this repository; the public repo has no private past to refuse, so nothing there
   runs it. In the step-5 commit: delete the script, remove its two lines from `make check-docs`,
   delete the `check-public-tracker` target, and remove the `.github/ISSUE_TEMPLATE/config.yml`
   entry from `ABSENT` in `scripts/check-doc-index.py`. The check fails closed — exit 2 — once its
   target is gone, deliberately: leaving the wiring behind reddens `make check-docs`, and the fix
   is this step, not pointing the check at an empty file.


```sh
PUB=scotthawes/PSPalatro
PRIV=scotthawes/PSP-latro
W="${TMPDIR:-/tmp}/tracker-migration"; mkdir -p "$W"
```

## 1. What moves

Move an open issue when **all three** hold:

- its body reads as a report a stranger could act on — the problem, the reproduction, and the
  expected behaviour, with the private context removed;
- its discussion does not quote the licence or provenance findings (#2608, #2615 and anything
  downstream of them stay private, because that thread cannot be had in public);
- it carries no game-derived file — no `.love` archive, no extracted Lua, no sprite, no captured
  frame, no screenshot of rendered game content.

If an issue fails on the second or third test it stays private even when the first holds. There
is no "move it and delete the attachment": the public issue is a new record, and the private one
remains the evidence.

## 2. Create the label set

```sh
gh label create needs-triage    -R "$PUB" --description "Not yet looked at"        --color fbca04
gh label create needs-info      -R "$PUB" --description "Waiting on the reporter"   --color d876e3
gh label create bug             -R "$PUB" --description "Something isn't working"   --color d73a4a
gh label create enhancement     -R "$PUB" --description "New feature or request"    --color a2eeef
gh label create ready-for-agent -R "$PUB" --description "Ready for an agent"        --color 0e8a16
gh label create ready-for-human -R "$PUB" --description "Needs a human"             --color 1d76db
gh label create wontfix         -R "$PUB" --description "Will not be worked on"     --color ffffff
gh label create in-progress     -R "$PUB" --description "Maintainer has seen a claim comment" --color 0075ca

# The wayfinder set the public document documents, created up front so its section is
# true the day a map publishes. An unused label costs a line on a filter.
gh label create wayfinder:map        -R "$PUB" --color 6f42c1
gh label create wayfinder:research   -R "$PUB" --color 6f42c1
gh label create wayfinder:prototype  -R "$PUB" --color 6f42c1
gh label create wayfinder:grilling   -R "$PUB" --color 6f42c1
gh label create wayfinder:task       -R "$PUB" --color 6f42c1
```

Do **not** copy the private repo's label set wholesale. Two labels there are malformed —
`enhancement a2eeef` and `wontfix ffffff` carry their colour in the name — and copying them
copies the mistake into a fresh repo where nothing needs it. The list above is the set the
public document names, and nothing else.

## 3. Inventory the candidates

```sh
gh issue list -R "$PRIV" --state open --limit 200 \
  --json number,title,labels,updatedAt \
  --jq '.[] | "\(.number)\t\([.labels[].name] | join(","))\t\(.title)"' > "$W/open.tsv"
```

Measured 2026-11-29: 39 open issues. Read `open.tsv` against §1 and write the numbers you choose
to move into `$W/move.txt`; the rest are explicitly left, which is a decision recorded here, not
a queue someone re-reads later.

## 4. Copy one issue

```sh
n=2614
gh issue view "$n" -R "$PRIV" --json title --jq '.title' > "$W/$n.title"
gh issue view "$n" -R "$PRIV" --json body  --jq '.body'  > "$W/$n.body.md"
```

Read `$W/$n.body.md` before it goes public. Strip any private issue URL — a stranger who follows
it gets a 404 and learns the tracker exists — and strip anything §1 disqualified. The body is a
report, so it may be rewritten; it does not have to be a verbatim copy.

```sh
url=$(gh issue create -R "$PUB" \
  --title "$(cat "$W/$n.title")" \
  --body-file "$W/$n.body.md" \
  --label needs-triage)
echo "$n -> $url" >> "$W/moved.tsv"
```

Record the mapping in the private issue, where a reader with access can follow it:

```sh
gh issue comment "$n" -R "$PRIV" --body "Copied to the public tracker: $url"
~/.config/opencode/scripts/gh-safe-close.sh "$n" -R "$PRIV"
```

`gh-safe-close.sh` refuses when the issue still has dependents, sub-issues or an open PR naming
it. A refusal here is information, not friction: it means the thing you are closing is still
carrying live work, and the public copy is not a substitute for the private edge. Its
sub-issue and dependency queries read **one** repo, so it cannot see an edge that crosses into
the public tracker — check the private issue's children by eye before forcing.

The public body carries no link back. The private record is where the pair is linked, because
only one direction is readable by the maintainer and neither is readable by a stranger.

## 5. What to leave

| Leave | Why |
|---|---|
| Closed issues and merged PRs | Out of scope for the move; the map excludes the 1155 PRs and the closed history. A decided issue's evidence does not travel, only the summary it carries. |
| Maps (`wayfinder:map`) and their edges | A map's frontier and dependency graph are per-repo queries. Shaping them needs write access, so maps stay private and public tickets are plain issues. |
| Any issue quoting licence or provenance findings | That discussion cannot happen in public before the memo, and the answer is a legal position rather than a technical one. |
| Issues carrying game-derived files | `.love`, extracted Lua, sprites, captured frames, rendered screenshots. The public repo's whole rule is that none of these are in the tree. |
| `in-progress` label debt | Nothing to migrate: the public convention sets the label only after a maintainer sees a claim comment. |
| The `claims/issue-*` refs | They are private branches carrying session ids in their commit messages (#2622). The public repo is pushed with `refs/heads/main` only; do not mirror them. |
| `gh-safe-close.sh` | Maintainer-local tooling, not in the repo. If the public tracker is to have the dependent check at all, copy the script in as its own change — not as part of the move. |
| The malformed labels | See §2. |

## 6. The claim command that cannot work

The private convention opens with a Git-ref lease. Do not port it, and do not document it in the
public repository:

```sh
bash scripts/issue-lease.sh claim <issue> <session-id>
```

Both directions fail, and neither says why:

- **In a fork** it pushes `claims/issue-N` to the fork's own remote, exits **0**, and arbitrates
  nothing. The maintainer's `status` reads the base repo and answers "unclaimed" while the
  contributor believes they hold a lease. It is a silent no-op.
- **In a clone with no push access** the push is refused, the ref is absent afterwards, and the
  command exits **1** — which the private instructions define as "already claimed by another
  session, stop". It is a false block: the code cannot tell permission denied from a lost race.
- On any repository that keeps the refs, the claim's commit message publishes a session id.

**What replaces it — the claim is a comment:**

```sh
gh issue comment <N> -R "$PUB" --body "I'm taking this."
```

The maintainer, on seeing the comment, records the claim in the only place a stranger cannot
write:

```sh
gh issue edit <N> -R "$PUB" --add-label in-progress --add-assignee @me
# and on handoff or abandonment
gh issue edit <N> -R "$PUB" --remove-label in-progress --remove-assignee @me
```

This is an honour system, and the cost is stated: two contributors can claim the same issue in
the same hour and the maintainer learns at PR time. What it buys is that the claim is visible to
everyone, including the person making it, and that no command can tell a stranger "someone else
has this" when nobody does.

## 7. Verification after the move

The document-level check is **not** part of this list: it judges the draft before step 5 and is
retired in step 6. Once the file has moved, there is no target left for it in this repository, and
the public copy is judged by the public repository's own docs gate. What remains is what only
`gh` can answer, against the public tracker:

```sh
# nothing in the public tracker points at the private one
gh issue list -R "$PUB" --state all --search 'scotthawes/PSP-latro in:body' --json number,title

# the claim label is not pre-populated on the copy
gh issue list -R "$PUB" --label in-progress --json number,title
```

The first must return `[]`: if it does not, a body still carries a private URL and the copy
leaked a pointer it cannot resolve. The second should be empty immediately after the move —
`in-progress` is set by a maintainer who has read a claim, never by the copy. (`--search` was
verified against this repository's 39 open issues on 2026-12-02; it returns exactly the issues
whose bodies carry the slug, so an empty result is a measurement rather than a silent failure.)
