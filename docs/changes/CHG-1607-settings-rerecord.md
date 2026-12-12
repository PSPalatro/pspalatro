---
type: change
status: archived
area: project
tags: [chg, settings,rerecord]
created: |
---

# CHG-1607-settings-rerecord

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |
| Issue | #1607 |

## Context

The `settings` golden did not match the tree it was committed beside. Measured on `main`:

    make golden-test GOLDEN_SCREENS="settings:6"
      pixels_over_tolerance 2616 (2.0% of 130,560), max_channel_diff_any_pixel 212,
      within_tolerance false — in the band x 155..429, y 3..158.

**Attribution, by controlled experiment**: with *only* `src/ui/ui_settings.c` reverted to `5c26290d^` (pre-#1571) the same arm against the same golden reads `pixels_over_tolerance: 11`, `max_channel_diff_any_pixel: 33`, `within_tolerance: true`. One file, same golden, the verdict flips — so the frame is #1571's intended `Play/Discard` label replacing the raw `0/1` in the Button Position row, recorded #1571 never happened. Not a regression: a re-record that nobody did, and that nothing was in a position to notice, which is #1534's subject.

This is a golden commit of its own (the recorder's convention: `.raw`, `.png` and `golden.json` together), and its own record because the repo keys one landing to one record id (CHG-1551) — #1534's record is already on `main` for the guard half.

## Approach

`make golden-update GOLDEN_UPDATE_ARGS='--screens "settings:6"'` in this worktree (a deployed runtime is required; CI has none — see #1534), then the arm re-run to prove the anchor is good, then the three files committed together.

The first attempt used `make golden-update GOLDEN_SCREENS="settings:6"` — the invocation #1534 printed and `AGENTS.md` repeated, which the recipe **ignores** (it forwards `$(GOLDEN_UPDATE_ARGS)`): the script fell back to every screen and started at `[menu]`. It was killed before writing anything (`git status tests/integration/golden/` was clean). #1602 corrects the instruction and makes the ledger print the forwarded variable it reads out of the recipe.

The checker's anchor wording is corrected in the same branch: the recorded string is `git describe --tags --always` output from the harness itself (`ppsspp_headless_smoke.sh:340`), so `v0.14.2-926-g4f2652c3` is the **live** form — an earlier draft of the #1534 record called it "retired, pre-#1369", which is wrong, and the ledger was printing that wrong note on every run.

## Tasks

- [x] Re-record `settings` with the forwarded-variable invocation
- [x] Prove the arm green afterwards
- [x] Correct the checker's anchor wording (`git describe` is the live form, not a retired one)
- [x] Mark the re-record landed in `CHG-1534` and correct its `retired form` lines
- [ ] Whether a stale golden should fail a build — **#1600**, not here

## Verification

- `make golden-update GOLDEN_UPDATE_ARGS='--screens "settings:6"'` → `UPDATE_RC=0`; `git status` shows exactly three golden files changed: `settings_frame_120.raw`, `settings_frame_120.png`, `golden.json`.
- The arm afterwards: `pixels_over_tolerance: 4`, `max_channel_diff_any_pixel: 34`, `within_tolerance: true`, `GOLDEN PASS [settings]: frame matches golden within tolerance`.
- The record's new anchor is `v0.14.2-926-g4f2652c3`, and the ledger prints `settings … 1 commits behind` where its neighbours read 110–357: the visible difference between a golden somebody re-recorded and one nobody has.
- `python3 tests/unit/check_golden_fixtures.py` → rc 0: filenames, sizes, `sha256` against the record, mutual distinctness, every anchor resolved and on the integration line, gate parameters matching the harness, seed matching the port.
- `bash tests/unit/check_golden_fixtures_selftest.sh` → 14 checks, 14 passed (the control arm included).
- `make test` → the branch's run.

## Context sync

- [x] `docs/changes/CHG-1534-golden-anchor-ledger.md` — the re-record marked landed, and its anchor-form claim corrected
- [x] `tests/unit/check_golden_fixtures.py` — the anchor wording and its comment
- [x] No `docs/project/*` change: no command, path or ownership moved (`make golden-update`'s invocation is documented in `AGENTS.md`, corrected under #1602)

## Notes

- This is the shape #1534 exists to catch: a screen changed, the golden did not, and the only thing between that and a silent green was a manual capture somebody has to choose to run. The anchor ledger now says `settings: 1 commits behind` out loud on every run, which is the closest thing to a fix that survives without a runtime in CI.
- Worth knowing for the next re-record: the harness kills every PPSSPP on the machine, so `golden-update` refuses while another session's sweep runs (`BUSY`). Both this re-record and the first, mistaken attempt were queued behind other sessions' captures.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
