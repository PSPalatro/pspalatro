---
type: doc
status: done
area: project
tags: [status, index]
---

# PSP-latro — project status

**Current** — the one page for where the port stands: what is complete, what is left, and why the
part a player notices has moved slowly. It points at the documents that own the detail rather than
restating them.

<!-- BEGIN generated: make status -->
**Verified:** 2026-12-10, `origin/main` at `da69d94f` (build `v4270`). Generated — `make status` rewrites this block; the commands are in the appendix.

| | |
|---|---|
| Build | `v4270` — `git rev-list --count`, not a semver release |
| History | 4270 commits, 1415 merges, since 2025-09-27 |
| Queue | 56 open issues, 1416 closed, 1265 merged PRs |
| Code | 61k lines of C in `src/`, 51k in `tests/`, 29k shell, 107k docs |
<!-- END generated: make status -->

---

## The short version

The port is **content-complete and release-incomplete**. Both planned roadmaps are worked off
(v1.5 34/34, v1.6 16/17), the content audit reports no verified parity gaps **beyond the four fixed
in #2138**, and what remains open is polish, hygiene and one hardware pass.

The part a player notices — animation and UI feel — is the part with the weakest evidence. The
audits count whether the reference's call sites *exist*; they do not measure whether the result
*looks* right. Motion work has been slow for three structural reasons (below), and none of them is
"we don't know how".

## Where it stands

The page's figures are generated (`make status`) and its judgements are not; the rows below are the
judgements.

| | |
|---|---|
| Content parity | 150/150 jokers, 22/22 tarots, 12/12 planets, 18/18 spectrals, 32/32 vouchers, 5×3 boosters, 20 challenges, 24/24 tags, 28 boss blinds — *"No verified parity gaps remain as of 2026-08-14"* — superseded by #2138, which found and fixed four joker predicate defects the claim did not cover — plus a named register of deliberate deviations. Detail: `docs/feature-parity.md` |
| Roadmaps | `docs/roadmaps/v1.5.md` — 34/34 stories closed. `docs/roadmaps/v1.6.md` — 23/24 closed; the exception is #1063 (hardware) |
| Verification | frame sequences per animated flow (`make golden-seq`) alongside the per-screen sweep (`make golden-sweep`), `make pre-merge-check`, a scripted-input QA driver with stage markers (`docs/qa/README.md`), a Docker Linux mirror for the sanitizer run |
| Hardware | **never run on a real PSP.** Every verdict the project holds is PPSSPP plus host tests (#1063) |

Both roadmaps still read as live plans although their stories are closed — treat them as the
*record of what was planned*, not as a to-do list. New work is filed as issues.

## What is left

In player terms the open work falls into four areas — the animation front; hygiene and architecture;
evidence and process; and the hardware pass. Which issues are open right now is generated rather
than typed:

<!-- BEGIN generated: make status issues -->

- **[ui]** — #2739
- **untagged** — #1063, #2433, #2451, #2452, #2491, #2492, #2493, #2495, #2519, #2520, #2521, #2526, #2527, #2530, #2532, #2533, #2538, #2546, #2552, #2555, #2559, #2567, #2568, #2569, #2585, #2588, #2592, #2593, #2594, #2595, #2596, #2602, #2606, #2613, #2618, #2656, #2658, #2661, #2666, #2670, #2671, #2675, #2676, #2680, #2682, #2684, #2689, #2734, #2736, #2737, #2744, #2746, #2748, #2770, #2793

56 open issues, grouped by the tag on each title; `gh issue list --state open` has the titles.
<!-- END generated: make status issues -->

The framing of each area is a judgement and is argued below:

- **Animation and feel** — the front, tracked by #1482; its shape is the section that follows.
- **Hygiene and architecture** — #1334 (screens build themselves inside their own draw function), #1336 (asset & UI pipeline tracking), #1525 (`cashout_def` invariant), #1536 (the incremental diff path has no production caller)
- **Evidence and process** — #1534 (the settings-golden claim), #1532 (CI refused account-wide — see the ruling below)
- **Hardware** — #1063, which the animation front depends on (see the third structural reason)

## The animation front

**The plan exists** — #1482 is the tracking issue, children in dependency order. The current map is
`docs/design/animation-coverage-2026-09-15.md` (37 rows of `docs/animation-requirements.md` §1–§5
probed against `src/` at `1423c2e1`): **37 wired, 0 partial, 0 not audited** — **corrected
2026-10-13 (#2281):** the 2 partials mis-verdicted the tree (§2.2's tilt is mouse-only,
§3.8's sound was wired; the last real gap, the crumple layer, lands with this change).
The shortfall was
ranked to three items and **all three have since landed**:

- #1486 — the jiggle accumulator wired at the seven inlined juice sites — landed via PR #1492,
  reached `main` in `2373cdbb`
- #1485 — audio pitch parameter, 16 wired sites, missing `tarot2.ogg` added — landed via PR #1497,
  reached `main` in `2373cdbb`
- #1481 — per-letter text effects (§5.8), the last unported primitive — closed

The two merge shas originally cited here (`c60f2506`, `0a3eddbb`) are pre-rewrite and are **not**
reachable from `github/main`; the work is, which is the claim that matters. Cited here as the
`main`-reachable commits instead, per the rule in `docs/project/GIT_WORKFLOW.md` that a fix is
landed when it is reachable from the line you build from.

Every primitive the reference uses has a port equivalent: `juice_math.c`, `move_math.c`,
`idle_motion.c`, `hover_feedback.c`, `shake_math.c`, `particles.c`, `edition_sheen.c`,
`soul_float.c`, the `entity_event.c` dissolve/materialize/explode family, `joker_sustain.c`.

### Why it has been slow — three structural reasons

1. **Motion is captured but nobody is required to look at it.** This was worse, and it was fixed:
   the harness used to compare one picture per screen, dumped at `frame == 120`
   (`src/main.c:661`; screen selection `src/main.c:541-564`), so a change to the deal stagger, a
   juice impulse or a dissolve duration either happened to land on that one frame or was not
   evaluated at all. **#1479** landed `c6ffdca6` — `make golden-seq` captures a frame *list* per
   animated flow (`ingame_f008`…`ingame_f072`, 7 frames, committed as `.png`/`.raw` pairs) rather
   than one frame per screen. What remains true is narrower and is a human step the machinery
   enables but does not perform: nothing *forces* anyone to compare those frames against the
   reference's own duration and amplitude, so a motion change can still land unremarked. That is
   what next step 2 (the review sheet) is for.
2. **This host cannot measure animation cost.** A software rasteriser does not pay for fill: a
   scoring burst measured 2.527 ms median against 2.592 ms for the 200 idle frames before it
   (#1509, on the frame split from #1480). There is therefore no reliable before/after or
   burst-vs-idle check, which is why #1481's per-frame cost has never been bounded. #1521's
   `draw_work` counters give a *work* comparison where *time* is not measurable — on the played-hand
   flow `blend_px` moves with motion (160,921 vs 127,365 idle max) while the submitted-quad count
   stays flat.
3. **Smoothness and cost exist only on hardware.** #1063 is load-bearing for this front rather than
   a completeness checkbox — it is the only instrument that can answer "does this animate acceptably
   on a PSP".

Two consequences worth stating plainly:

- The coverage audit counts **wiring**, and says so itself: *"A row is wired only where a real call
  site exists; comments and headers do not count."* Wired is not "correct", and it is not "looks
  right". Feel is the level below the audit, and nothing currently measures it.
- Parameter work is nonetheless **decidable, not guesswork**: the reference Lua is readable straight
  out of the runtime zip — `unzip -q "$RUNTIME/Balatro.exe" -d <local>/tmp/balatro-love` yields the 46
  reference `.lua` files, and values are cited by line (that is how #1495's screen-shake default was
  verified).

### Free, blocked, in flight (checked 2026-09-18; **stale — re-checked 2026-10-03**)

The 2026-09-18 snapshot below named eight issues as free, blocked or in flight. **All eight are now
closed** (#1479, #1481, #1494, #1495, #1525, #1549, #1548, #1522), so this section no longer
describes available work and is kept only as the record of what was true then. Treat the queue as
the live source — `gh issue list --state open`, or the generated block above — not this list.

- **Free and ready (then):** #1549 — the chip popup had no `chips2` sound and no juice; the sample
  was already in the archive, so it needed an enum entry and a mapping, the same shape #1485 used
  for `tarot2`. And #1522 — hand-focus choreography, authored from the maintainer's own notes on
  the card-motion breakdown: a *decision* issue, not a coding task.
- **Free but blocked (then):** #1548 — the boss-warning blind-sprite kick waited on #1494's sidebar
  migration, which was in flight.
- **In flight by sibling sessions (then):** #1479, #1481, #1494, #1495, #1525 (all carried
  `in-progress`).

## Recommended next steps, in order

Steps 1 and 3 below are **closed** (#1549, #1522) and are kept for the record rather than as advice.
Steps 2 and 4 still stand.

1. ~~**#1549**~~ — **closed.** Was: small, visible and audible, the cheapest real improvement to
   what a player perceives.
2. **A motion review sheet** — one page per flow: the captured sequence frames side by side, with
   the reference's own duration and amplitude quoted from the Lua. This is the artifact that turns
   "it feels wrong" into "frame 3 lands late; amplitude is 0.05, not 0.5". The capture side now
   exists — `make golden-seq` produces the frame lists (reason 1 above) — so what is missing is
   only the comparison a person performs. It replaces a wiring count with something a person can
   look at.
3. ~~**#1522 to a decision**~~ — **closed.** Was: an options page with the reference's intent and
   the 480×272 overlap constraints, then implement what is chosen.
4. **#1063** — the measuring instrument for 2. Until it exists, no motion change can be shown to
   be affordable on hardware.

## Standing operational facts

- **CI runs, but it does not gate `main`.** **Corrected 2026-10-01** (#1966): the earlier ruling
  here — that the account's Actions jobs are refused, and that "across all 100 recorded runs, 0
  have ever passed" — **was wrong**, and the belief it encoded is what kept a real gate defect
  unfound. Two separate things were being conflated:

  - *No-log runs (2026-09-21 and earlier).* These are the account-level refusal and remain the
    historical explanation for them. `gh run view` returns `log not found` because the job never
    reached a step.
  - *The red runs since.* These **executed and failed for a real reason.**
    `actions/checkout` defaults to depth 1, so the docs-gate lane verified commits it could not
    see: `doc-status.py --check` resolved the sha `docs/STATUS.md` stamps and rejected it as "not a
    commit in this repository", and `check-chg-record.sh` diffed against a mainline base ref that
    was not fetched. Fixed as #1961 (`1176019d`), which sets `fetch-depth: 0` on that job.

  Measured on the real runner, on #1961's own branch:

  | head | result |
  |------|--------|
  | `afa27f36` (before) | failure |
  | `91af1a59` (after) | **success** |

  As of this correction there are **10 successful runs**, most recently 2026-10-01. So a CI result
  is now evidence, in either direction — the earlier instruction to treat it as no evidence is
  withdrawn.

  **What is still true, and still matters:** `ci.yml` triggers on `pull_request` only. There is no
  `push` trigger, so **no merge to `main` has ever produced a run** — every `main` entry in the
  run list is a no-log refusal run from 2026-09-21. A PR head is at least one merge ahead of
  `main` by definition, so CI verifies the branch and never the integration line. That gap is
  open (#1966), it is a runner-minutes decision rather than a defect, and until it is closed the
  local `make pre-merge-check` remains the authority for what is on `main` — with the evidence
  stated in the PR body, as before.

  **Telling "skipped" from "failing" (#1966).** A third state exists, and it is the one the
  checks UI cannot show you: a push that produced **no run object at all**. That happened on
  #1961's branch — `actions/runs?branch=…` returned `total_count: 0`, not queued and not
  pending, while the next push to the same branch ran normally. A red run executed and has a
  log; an absent run has produced no evidence at all. In the UI both read as "no green here",
  which is how a real defect (#1961) got explained away as an external excuse for ten days.

  Ask instead of squinting:

      make check-ci-runs PR=<n>          # or: python3 scripts/check-ci-runs.py --pr <n>

  It reports one of five verdicts, and the codes are distinct so a caller can tell them apart:
  `RAN PASS` (0), `RAN FAIL` (1), `PENDING` (0 — a run exists and has not concluded, which is a
  wait, not a finding), **`NO RUNS` (4)**, and `UNKNOWN` (3 — nothing was judged, so it never
  claims a verdict). `NO RUNS` prints the four causes already ruled out for #1966 and the four
  things to try next, and it deliberately does **not** name a cause: the evidence does not
  separate a GitHub-side skip from a configuration problem, and guessing would repeat #1532's
  error — a cause asserted for a run that never happened, from a log that does not exist.
- **The version is a commit count** (`VERSION_BASE := $(shell git rev-list --count HEAD)`). It only
  rises and it says nothing about readiness; there is no declared release line as of this page.
- **Claiming is a Git-ref lease** — `scripts/issue-lease.sh claim/release/status/renew`, 6 h TTL —
  with the `in-progress` label as the secondary guard.
- **A fix is landed only when it is reachable from `github/main`.** Check with
  `bash scripts/verify-fix-sha.sh --issue <n>` before closing anything.
- **A `Verdict: PASS` needs execution evidence** — a build log plus an emulator boot log plus
  captured frame or marker output. A code read is never a functional verdict
  (`docs/qa/README.md`).

## Appendix — method

The blocks marked `generated` above are written by `make status`
(`scripts/doc-status.py`), which is why no figure on this page is typed by hand. Everything else
here is a judgement, and the commands behind the judgements are below the generator's own.

```bash
make status                        # rewrite the generated blocks

# what the generator asks git
git rev-parse github/main          # the sha the page is stamped at
git rev-list --count github/main   # build number: the commit count
git rev-list --merges --count github/main
git log --reverse --format='%ad' --date=short github/main | head -1   # project start
git log --format='%ad' --date=format:'%Y-%m' github/main | sort | uniq -c   # per month
for a in src/ src/ui/ tests/ docs/ scripts/ assets/ .github/; do
  git log --oneline github/main -- "$a" | wc -l                   # commits per area
done

# what it asks gh
gh issue list --state open   --limit 2000 --json number --jq length
gh issue list --state closed --limit 2000 --json number --jq length
gh pr    list --state merged --limit 2000 --json number --jq length

# the judgements, re-derivable by hand
git show github/main:docs/roadmaps/v1.5.md | grep -oE '^\| *[0-9]{3,4}'   # then gh issue list --state all
gh issue view 1482 --json body                  # the tracking issue: children, dependency order, owners
head -40 docs/design/animation-coverage-2026-09-15.md   # coverage rows, method, deliberate deviations
```

Detail owners, so this page never has to be the source of truth: content parity —
`docs/feature-parity.md`; motion coverage — `docs/design/animation-coverage-2026-09-15.md`; the
motion spec — `docs/animation-requirements.md` (with `docs/archive/visual-animation-audit.md` superseded for
motion, kept for its art and asset-pipeline findings); motion tracking — #1482; QA and evidence
policy — `docs/qa/README.md`; hardware — `docs/qa/hardware-bench.md`.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
