---
type: change
status: archived
area: project
tags: [chg, sweep,flake,retry]
created: |
---

# CHG-1542-sweep-flake-retry

| Field | Value |
|-------|-------|
| Created | 2026-09-18 |
| Issue | #1542 |
| Covers | the sweep retry *and* the re-record verification (the slug predates the second) |
| Owner | build agent |

## What

One golden capture came back 4004 px different from the anchor that the same screen's recording had just
written. It has not reproduced: thirteen later captures across two screens, on both home policies
(cleared before each, and cleared once), were byte-identical to each other and to their anchor. So the
honest statement is that captures are deterministic in this environment and an anomaly happened once,
with no rate established — a single capture is a sample rather than a verdict, and it must not become
either a false failure or a silently stored baseline. (`ingame`, the screen the notes call a poor control,
differs from its anchor in 226 pixels whose largest channel delta is 3 and none over the 8/channel
tolerance — `over=0`, sub-tolerance precision noise rather than content drift, so the older "84 then
175 px over" readings were tips where anchor and screen had genuinely diverged, not capture noise.)

`scripts/golden-sweep.sh`:

- **retries a failing screen once** and prints both attempts' readings. Agreement between the two is
  what makes a failure real; disagreement prints `FLAKE` with both numbers and does not count as
  failing (the screen did match on the second capture, and every observation so far has the second
  capture correct). A flake exits 0 with the count showing it, so the instability is visible rather
  than reading as either a clean pass or a broken screen.
- **`mkdir -p build`** before the per-screen logs. A fresh worktree has no `build/`, so the log
  redirect failed and every screen reported `CANNOT RUN` — a statement about the harness's own
  directory rather than about any screen. Found by running the script in a clean worktree.
- the reading of each attempt's record happens after deleting it, so a record present is that
  attempt's. Previously an earlier run's leftover could be read as a result — that is how a screen
  which was never compared (sweep aborted at the screen before it) came back reading `over=0`.

`Makefile`:

- `golden-test`'s loop still stops at the first failure — a gate should — but now prints a pointer to
  `make golden-sweep` when it does, because otherwise the screens behind the failure are neither
  compared nor mentioned. The strict gate and the full survey are different jobs; the failure message
  now names the second.
- **the list of record is split from the run's scope.** `GOLDEN_ALL_SCREENS` is every golden the repo
  commits; `GOLDEN_SCREENS` defaults to it and is what a run narrows. Both distinctness checks now use
  `GOLDEN_ALL_SCREENS`, because a narrowed run cannot see that a record captured the wrong screen: one
  screen is trivially distinct, and neither the provenance check (a frame against its own record) nor a
  re-record's self-verification can tell either. This is the gap that let a `settings:5` record — 5 is
  run_setup — store run_setup's frame as settings with every guard agreeing. Both scripts read the list
  of record to match.
- the `golden-sweep` rationale records the retry and what a flake means for the exit code.

`scripts/golden-update.sh`, new, and `make golden-update` now calls it:

- **`make golden-update` records and then verifies.** A capture is not deterministic, and the raw
  recorder stores whatever it captured — so one flaky capture redefines the baseline. That anchor then
  disagrees with the screen it pins while its provenance check still passes (the update path keeps
  frame and metadata in sync by design: this is how a stale settings anchor stayed green for forty
  commits, #1534). Each screen is now recorded, re-captured against the anchor just written, and
  **reverted to its previous three files** if the two disagree — an unverified anchor is worse than a
  failed update, and the operator is present for an update while re-running is cheap. Exit 1 with
  both logs named; `GOLDEN_UPDATE_ARGS="--no-verify"` keeps the raw behaviour.
- **the preview PNG is kept when the frame did not move.** The harness regenerates the preview from
  the captured frame and it does not reproduce byte-for-byte — measured on a real update: the `.raw`
  was byte-identical while the `.png` went 68465 -> 69207 bytes, which reads as a frame change and is
  not one. The `.raw` is the anchor; an unchanged frame keeps the committed preview.
- **the raw recorder is still reachable as `make golden-record`**, which the verified target drives.
  It has to be a separate target because the verified one cannot call itself.

## Evidence

The distinctness gap and its closure, run directly rather than argued: duplicating one golden's bytes
over another and checking the full list gives

    GOLDEN DISTINCT FAIL: screens share a frame — the capture is not reaching them:
      blinds, settings are all 69160eaeb5a128df...        exit 1

while the same check over a single screen returns `1 screens, 1 distinct frames`, exit 0 — the gap. With
the split above, a narrowed `make golden-test`/`make golden-update` runs distinctness over every
screen, so the duplicate is caught in the run that creates it.

`scripts/golden-update.sh` driven by a stub `make`, with the anchor seeded to a known value so the
revert is asserted byte-for-byte rather than assumed:

    record + verify agrees          RECORDED, anchor = the new frame        exit 0
    verify disagrees                REJECTED, anchor reverted to ORIGINAL   exit 1
    record cannot run               CANNOT RUN, anchor reverted to ORIGINAL exit 2
    --no-verify                     RECORDED without a second capture      exit 0
    --check-only                    CLEAR, nothing recorded                exit 0


`scripts/golden-sweep.sh` driven by a stub `make` (no emulator) across five cases, each asserting the
exit code:

    flake (fails, then matches)          FLAKE blinds, 4004 px -> 0 px      exit 0
    failure (fails both attempts)        FAIL blinds, 4004 px both times   exit 1
    no capture either attempt            CANNOT RUN, harness reason named  exit 2
    fail then pass behind it             FAIL blinds + PASS shop reported   exit 1
    all clean                            PASS both                          exit 0

The fourth case is the one this issue exists for: before this change the sweep stopped at `blinds` and
`shop` was never compared, and in the sweep that prompted it the un-compared screen's stale record read
as a pass.

Then on the real harness, `make golden-update GOLDEN_UPDATE_ARGS="--screens blinds:1"`: the record
step wrote `GOLDEN UPDATED` for `blinds`, the verification step read `golden provenance OK` then
`GOLDEN PASS [blinds]` with `over=0 max=0`, the distinctness check reported 8 screens / 8 distinct
frames, and git showed the `.raw` **unchanged** — a re-record of a stable screen reproduced the
committed frame byte-for-byte, so the anchor is correct and no golden change was warranted. Only the
preview `.png` differed, which is the observation the keep-the-preview rule above comes from.

The sweep's own earlier real-harness run: `blinds`' golden mutated (3000 px to white, its recorded
`sha256` updated so provenance passes and the *pixel* comparison is what fails), sweep over
`blinds:1 shop:3` — `FAIL blinds` after two attempts with both readings printed, `shop` still compared,
exit 1. Goldens restored afterwards; the tree carries no golden change from this verification.

`shellcheck scripts/golden-sweep.sh` clean; `bash -n` clean; `make -n` exercised the recipe (see below)
and the new hint printed on a real `exit 2`.

## Not in this change

- **The non-determinism itself is unattributed.** The retry is a mitigation, not a cause fix. Worth
  measuring: frame-120 timing (the harness notes record a per-frame `debug_log` write perturbing that
  sample), or the first boot after a cleared home. Until then every verdict is one sample.
- **The 652-px tolerance still hides drift smaller than itself.** A stale anchor whose delta is under
  the budget passes the pixel comparison, and nothing catches it. That is a review-policy question
  (re-record the screens a landing touches) rather than a guard, and it belongs to #1534.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
