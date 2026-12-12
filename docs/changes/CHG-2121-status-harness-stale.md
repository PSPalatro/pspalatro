---
type: change
status: done
area: docs
tags: [chg, docs, status, docs-drift, doc-status]
created: 2026-10-03
---

# CHG-2121-status-harness-stale

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

#2121: `docs/STATUS.md` described the capture harness as **one frame per screen at `frame == 120`**
and named **#1479 as the outstanding fix**, on a page whose own author had closed it the day before.
#1479 landed `c6ffdca6` with a `make golden-seq` target and committed per-frame `.png`/`.raw` pairs.

The claim is load-bearing: STATUS.md:36 says *"the part a player notices has the weakest evidence"*,
and reason #1 of "three structural reasons motion has been slow" was the top blocker. A reader
deciding where to spend effort was told it was unfixed when it was fixed.

Every figure in the issue reproduces on `main`. Verified before editing:

```
git ls-tree github/main tests/integration/golden/ --name-only | grep -c 'ingame_f'   # 14
grep -n '^golden-seq:' Makefile                                                    # 1125
gh issue view 1479 --json state --jq .state                                         # CLOSED
```

## Scope: this is the *stale* subclass, and the generator already exists

The issue's class note splits six sibling docs issues into two. This one is **stale** — true when
written — and for that class the right fix is the generator, not a hand-edited number.

`scripts/doc-status.py` already regenerates two blocks of this page (`make status`), and the claims
at issue are **outside** both of them:

| Block | Lines | Owns |
|---|---|---|
| `BEGIN generated: make status` | 14–23 | build, history, queue counts |
| `BEGIN generated: make status issues` | 59–72 | open issues by tag |

Both target passages (line 47, lines 98–102) are hand-maintained prose, so they survive `make
status` and are mine to edit. The one genuinely generated claim — the `[anim]` open-issue list at
line 61 — **fixed itself** when I ran `make status`: #1479 and #1482 dropped out because they are
closed. That is the generator working as designed, and it is worth noting that the prose around it
was the part that needed a human.

## Approach

Fix the named claims, and while verifying them, fix the ones I found in the same passages that the
issue did not name — because they are the same defect in the same lines, and leaving them would
leave the page wrong in a way the issue's own framing predicts.

1. **Line 47** — the Verification row now says frame sequences per animated flow (`make golden-seq`)
   alongside the per-screen sweep, not "one golden frame per screen".
2. **Reason #1** — rewritten. States what was true, that #1479 landed `c6ffdca6`, and what remains:
   sequences are captured, but nothing *forces* a human to compare them against the reference's
   duration and amplitude. That is a human step the machinery enables and does not perform — the
   issue's own "honest half", kept rather than overclaimed into "solved".
3. **Shortfall arithmetic (issue item 3)** — the page said "two have since landed" with #1481 open.
   **All three have landed**; #1481 is closed. The arithmetic now says so.
4. **"Free, blocked, in flight"** — a dated snapshot (`checked 2026-09-18`) naming eight issues as
   available. **All eight are closed.** Marked stale with the date re-checked, and the individual
   bullets kept as the record of what was true then. Same class, same page, adjacent lines.
5. **"Recommended next steps"** — steps 1 and 3 are closed issues presented as advice. Struck
   through with what each was, and steps 2 and 4 kept as the live advice. Step 4's cross-reference
   "the measuring instrument for 1–3" was renumbered to "for 2", since 1 and 3 no longer stand.

### The sha citations were wrong in a second way

The shortfall list cited `c60f2506` and `0a3eddbb` as landed. Both commits exist, and **neither is
reachable from `github/main`** — they are merge commits living on side branches. The *work* is on
main, but reached it by a different commit, so the citations were unverifiable as written. Per
`docs/project/GIT_WORKFLOW.md` (a fix is landed when it is reachable from the line you build from),
I cite the `main`-reachable commits instead and say plainly why the originals were replaced. This is
the #1252 shape: a sha naming a branch, presented as naming the product.

## A gate failure I had been mis-attributing

`doc-status.py --check` has failed on **every** PR this session — the #2043, #2072 and #2093 runs
all reported `docs/STATUS.md stamps build v3273, but 377d10a5 is v26`. I recorded it as
pre-existing repo state each time, verified against a clean `--detach` worktree.

That was wrong, and the cause is worth recording because the verification method was what hid it:

```
$ git rev-parse --is-shallow-repository     # in the shared parent repo
true
$ git rev-list --count 377d10a5
26                                          # main's correct answer is 3273
```

The parent clone `<local>/projects/psp-latro` is **shallow**, so `rev-list --count` undercounts
and `--check` compares the true stamp against a truncated count. Both my branch *and* the clean
worktree were shallow, so "identical failure on clean main" was true and useless — it reproduced the
artefact rather than exonerating the repo.

`git fetch --unshallow` in the parent fixes it: `377d10a5` is v3273, and `--check` passes.

This matters beyond STATUS.md. `--check` is in the docs gate, so **the docs lane has been failing
locally on a correct page**, and any agent that trusted the local result was reading a false
negative. It also means the `make status` regeneration I ran *before* unshallowing would have
stamped `build v92` — a false figure committed into a merged document. I caught it on the v92-vs-v3273
discrepancy and restored main's stamp before unshallowing; the committed stamp is now v3339, verified
by `--check` against a full clone.

**The generalisable lesson:** "reproduces on a clean checkout" is a claim about the *tree*, and a
defect in the environment's clone reproduces in every tree it makes. Comparing two runs of the same
broken environment proves consistency, not correctness.

## Tasks

- [x] Verify every figure the issue cites, before editing.
- [x] Establish that both target passages are outside the generated blocks, so edits survive
      `make status`.
- [x] Correct line 47 (Verification row).
- [x] Rewrite reason #1: what was true, what landed, what remains.
- [x] Correct the shortfall arithmetic and the two unreachable sha citations.
- [x] Mark the dated work-queue section stale; all eight issues closed.
- [x] Strike the closed items out of "Recommended next steps" and renumber the cross-reference.
- [x] Run `make status`; confirm the generated `[anim]` list drops #1479 itself.
- [x] Diagnose the `doc-status.py --check` failure to its actual cause (shallow clone) and fix the
      clone rather than the document.
- [x] Regenerate the figures block with a verified count.

## Verification

- [x] `python3 scripts/doc-status.py --check` → `status page ok: stamped at build v3339, block
      present, no hand-typed figures` (exit 0). Was failing on `main` before the unshallow.
- [x] `make check-docs` — corpus reachable, every document marked, every link and backticked path
      resolves.
- [x] Every claim now in the page re-verified against git and the live queue: `golden-seq` at
      Makefile:1125, 14 `ingame_f*` sequence files on main, `c6ffdca6` an ancestor of main, and all
      eight issues named in the dated section confirmed CLOSED via `gh issue view`.
- [x] The generated blocks were **not** hand-edited — only `make status` wrote them.

### Deliberately not done

- **No new gate.** The issue's class note argues one checker should close all six siblings. That is
  a separate change with its own design question (which documents, which claim shapes), and this
  issue's scope is the STATUS.md rows. Landing a half-specified checker here would be the same
  overclaim this record corrects elsewhere. The six-issues-one-gate proposal is worth its own issue.
- **The `#2123` / roadmap figures were left alone** — landed separately in `6dd3a812` while this
  branch was open, so there was nothing to correct.

## Context sync

- [x] No — this change *is* `docs/STATUS.md`, the canonical corpus page
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md`
  - [ ] `docs/project/REFERENCES.md`
  - [ ] `docs/project/WORKFLOWS.md`
  - [ ] `docs/ARCHITECTURE.md`
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- **The generator is the lesson, not the prose.** Two claims in this page were typed numbers that
  nothing recomputed, and the machinery to recompute them already exists and is simply not run. The
  remaining three I fixed here are prose — they cannot be generated, only kept true — which is why
  they rot while the counts did not.
- **A dated snapshot is not a live list.** "checked 2026-09-18" was true when written and became
  actively misleading within a fortnight. Marking it stale with the re-check date is the honest
  form; deleting it would have destroyed the record of what was believed then, which is the same
  instinct that made #2093's change record worth keeping.
- **I corrected more than the issue named** (#1481's status, the work-queue section, the closed next
  steps, two unreachable shas). Each was in the same passages, verified individually, and left the
  page contradicting itself if fixed alone. That is a scope judgement and it is called out here so
  a reviewer can disagree with it rather than discover it.

## See Also

- [[docs/README|Documentation Map]]
- [[docs/changes/INDEX|Change Index]]
- [[HOME|Back to Home]]