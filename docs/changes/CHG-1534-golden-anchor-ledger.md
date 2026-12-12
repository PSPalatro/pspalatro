---
type: change
status: archived
area: project
tags: [chg, golden,anchor,ledger]
created: |
---

# CHG-1534-golden-anchor-ledger

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |
| Issue | #1534 |

## Context

#1534 asked a narrow question with a wide answer: *why did forty commits of half-screen drift in the `settings` golden never fail anything?* It listed three candidates and asked for the answer to be established before anything was changed. Measured, in order:

1. **The sweep does not include the screen — ruled out.** `GOLDEN_ALL_SCREENS ?= menu:0 title:4 blinds:1 ingame:2 shop:3 run_setup:5 settings:6 credits:10` and `GOLDEN_SCREENS ?= $(GOLDEN_ALL_SCREENS)`, so the default `make golden-test` sweeps `settings:6` with everything else.
2. **The comparison passed inside tolerance — ruled out.** The comparison script's verdict *is* the ratio: `within = bad <= ratio * N` over a 130,560-pixel frame at `TOLERANCE=8` / `TOLERANCE_RATIO=0.005`, and it exits `1` when that fails; `make golden-test` passes `--mismatch-exit 1`, so the loop stops on a mismatch. The 63,740 pixels the issue measured are 48.8% of the frame against a 0.5% band: had it run, it would have failed loudly.
3. **A path was exempted — ruled out, and replaced by the actual mechanism.** Nothing was exempted; the comparison is simply **not reachable** anywhere it runs. CI's golden step is wired with `--mismatch-exit 1` and blocking, but the comment above it is explicit: CI cannot provision the licensed `.love` archive, so the smoke **SKIPs (exit 0)** — and it forbids "fixing" that until CI can run the comparison. `scripts/pre-merge-check.sh` closes with the same disclaimer (#1511): "*NOT checked by this gate: the rendered frames … Run `make golden-test` in a worktree with a deployed runtime before calling a visual change verified.*" So the only pixel verdict is a manual local run, and **nothing recorded whether anyone had run it, or how old each golden's anchor was** — a stale golden was trusted precisely because it was green.

That gap is what this change closes, in the only currency available without a runtime: the **anchor**.

## Approach

`tests/unit/check_golden_fixtures.py` already covered fixture *integrity* (frame present, full size, `sha256` matching the record, mutual distinctness) and ran in CI's unit job. It now also covers the record's *standing*, all git-only:

- **Each golden's anchor commit must exist in this repository.** This is not hypothetical: the record's own `provenance` documents a past re-anchor forced because a previous record was "tied to a build of the retired developer line whose commit no longer exists in this repository, so nothing could verify it".
- **The anchor must be reachable from the integration line** (`github/main`, then `origin/main`, resolved through `scripts/lib/mainline.sh` — never a bare name, #1470). An anchor that is *missing* is reported as **"could not judge"**, distinct from "is NOT an ancestor" — the #1559 discipline, because one exit code for both answers nothing.
- **The anchor's age is printed on every run**, per screen, with the oldest named and the exact re-record command: the number the forty commits never showed anyone.
- **Every recorded screen must be in the default sweep** (mapped from the Makefile's `GOLDEN_ALL_SCREENS`), so a golden that can never be compared is itself a failure.
- **The record must describe the harness's gate, not a gate of its own**: the recorded `tolerance.per_pixel_max_channel_diff` / `max_diff_pixel_ratio` are compared against the harness's `TOLERANCE` / `TOLERANCE_RATIO`, and `rng_seed` against the seed the port fixes (`game_util_rng_seed`) — the "assert the ratio rather than the verdict" half of the issue, mechanised as configuration drift.

`tests/unit/check_golden_fixtures_selftest.sh` (new, wired as `check-golden-fixtures-selftest`, a prerequisite of `run`) proves that half can fail, on synthetic records in a throwaway directory: a sound record passes (control arm), an anchor that does not exist here fails, an anchor off the line fails, an unresolvable integration ref fails as *could not judge* and does not print "not an ancestor", a tolerance that is not the harness's fails, a recorded screen no sweep captures fails, and an anchor string naming no commit fails.

Deliberately **not** done, and parked as #1600: making "this golden's anchor predates commits that touch the code drawing its screen" a hard failure. That would make every UI-touching PR require a local runtime to go green, which is a process decision (and it needs a curated per-screen source map plus a waiver mechanism), not a tooling one.

## Tasks

- [x] Establish which of the three candidates it was, with evidence (above)
- [x] Anchor existence, ancestry, and the missing-vs-diverged distinction
- [x] The per-screen anchor ledger, printed every run, with the re-record command
- [x] Sweep-coverage check derived from `GOLDEN_ALL_SCREENS`
- [x] Recorded tolerance/ratio/seed checked against the harness and the port
- [x] Self-test with a control arm and six failure cases, wired into `run`
- [x] `AGENTS.md` golden bullet documents the anchor discipline
- [x] Re-record the stale `settings` golden — queued behind the capture lane (the harness's BUSY guard refuses concurrent captures because it kills every PPSSPP on the machine), then landed in this branch: `settings_frame_120.raw`, `.png` and `golden.json` as one deliberate commit, new anchor `v0.14.2-926-g4f2652c3`, the arm green again at 4 px over tolerance.

## Verification

- The **live instance**, measured today: `make golden-test GOLDEN_SCREENS="settings:6"` on this tree → `pixels_over_tolerance: 2616` (2.0%), `max_channel_diff_any_pixel: 212`, `within_tolerance: false`, located in x 155..429, y 3..158.
- **The attribution, by controlled experiment**: with *only* `src/ui/ui_settings.c` reverted to `5c26290d^` (pre-#1571), the same arm against the same golden reads `pixels_over_tolerance: 11`, `max_channel_diff_any_pixel: 33`, `within_tolerance: true`. One file, same golden, the verdict flips — so the drift is #1571's intended change (the `Play/Discard` label replacing the raw `0/1` in the Button Position row) landing without a re-record, not a regression. For contrast, the `menu` arm passes at 17 px over tolerance despite an anchor 348 commits behind: the goldens are otherwise robust, so this is a screen change nobody re-recorded, not general rot.
- **Correction to a measurement of my own**: an intermediate comparison reported 99.5% of pixels differing between "pre-#1571" and "today". It was comparing the *menu* capture against the *settings* capture — the menu arm had overwritten the capture path in between. The controlled single-file revert above is the comparison that carries the claim; the wrong pair is recorded here because a check that cannot be told apart from its own mistake is not evidence.
- **The re-record, landed**: `make golden-update GOLDEN_UPDATE_ARGS='--screens "settings:6"'` wrote the three files and the arm then read `pixels_over_tolerance: 4`, `max_channel_diff_any_pixel: 34`, `within_tolerance: true` — `GOLDEN PASS [settings]`. The new anchor is `v0.14.2-926-g4f2652c3`, and the ledger now prints it at **1 commit behind** while its neighbours sit at 110–357: the difference between a golden someone re-recorded and one nobody has.
  The first attempt at this used `make golden-update GOLDEN_SCREENS="settings:6"` — the form this record printed, and a no-op: the recipe forwards `$(GOLDEN_UPDATE_ARGS)`, so it fell back to every screen and started at `[menu]`. It was killed before writing anything. That instruction is corrected here and in `AGENTS.md`, and #1602 carries the fix and the `make -n` evidence.
- `python3 tests/unit/check_golden_fixtures.py` → rc 0, printing every anchor's age and the derived re-record command, plus `ok gate parameters match the harness (tolerance 8, ratio 0.005)` and `ok rng_seed matches the port's fixed seed (123456789)`.
- `bash tests/unit/check_golden_fixtures_selftest.sh` → **14 checks, 14 passed**, control arm included. The control arm caught a real bug while being written: it feeds a synthetic `v<count>_<sha>` build string, and the count-consistency check failed it until the fixture computed `git rev-list --count` — which is the check working.
- `make -C tests/unit check-golden-fixtures` and `… check-golden-fixtures-selftest` → green through the Makefile wiring; `make test` → see the branch's run.

## Context sync

- [x] `AGENTS.md` — the golden bullet now states the anchor discipline and the re-record command
- [x] The checker's own docstring carries the diagnosis (candidates 1-3 answered), so the next reader of the file does not have to re-derive it
- [x] #1600 filed for the policy question this change deliberately leaves open

## Notes

- The one thing that would have prevented the original forty commits is the one thing CI cannot have: a runtime. The ledger is the substitute — it cannot say a frame is *right*, but it says how old the anchor is, in every CI log, without a runtime.
- The anchor string is `git describe --tags --always` output from the capture harness itself, so its number is a distance from the last tag rather than a commit count and cannot be recomputed — the ledger judges the **sha** and says so. (An earlier draft of this record called that form "retired, pre-#1369": wrong. `v<count>_<sha>` is what `make version` prints, and the recorder does not write it. The count cross-check in the checker therefore only bites on a record written by hand in that form, which is the case its self-test exercises.)
- To re-record the stale one when the lane is free:
  `make golden-update GOLDEN_UPDATE_ARGS='--screens "settings:6"'` (verifies the new anchor, then writes `<screen>_frame_120.raw`, `.png` and `golden.json` together — commit them as one deliberate change).
  This line first read `GOLDEN_SCREENS="settings:6"`, which the `golden-update` recipe **ignores**: it forwards `$(GOLDEN_UPDATE_ARGS)`, so the script fell back to every screen and started at `[menu]` — caught by executing the instruction, fixed in #1602, and the ledger now prints the command it reads out of the recipe.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
