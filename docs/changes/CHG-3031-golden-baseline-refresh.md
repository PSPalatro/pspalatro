---
type: doc
status: done
area: project
tags: [golden, refresh, 2585, 3031]
---

# CHG-3031-golden-baseline-refresh

Issue: https://github.com/scotthawes/psp-latro/issues/3031

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

The committed 25-screen golden baseline was deliberately frozen/known-red
(#2585). `make golden-status` reported 25 of 25 anchors stale (309-792 commits
behind origin/main), and a full sweep matched 0/25. This is the single
deliberate all-25 refresh that the frozen-baseline record
(`CHG-2585-golden-baseline-status.md`) deferred to.

## Approach

- Provisioned a fresh worktree at `origin/main` `39b7e29a` and deployed the
  current tree's flat assets and fonts into the licensed runtime
  (`~/.config/ppsspp/PSP/GAME/PSPalatro`) before recording.
- Ran `make golden-status` first (confirmed 25/25 stale), then
  `make golden-update GOLDEN_UPDATE_ARGS='--all'`. The verified path recorded
  each screen, re-captured it against its new anchor, and accepted it only when
  the second capture agreed:
  - **25 recorded of 25, 0 rejected, 0 could not run**
  - `menu` verified at 104 px over tolerance (inside its 652 px budget); the
    other 24 at 0 px over tolerance.
  - `golden distinctness OK: 25 screens, 25 distinct frames`.
- Refreshed `tests/integration/golden/golden.json` anchors (`sha256` and
  `game_build` at `v0.15.0-216-g39b7e29a`) and the 50 `.raw`/`.png` files.
- Added `src/ui/ui_radius.h` to `shared_infra` in golden.json — it is reached by
  declared sources after the #2519/#2521 radius work and was the remaining
  `check_golden_fixtures.py` map gap.
- Ran `make golden-sweep --jobs 4` against the refreshed baseline.
- Updated the frozen-baseline policy text to live/refreshed in AGENTS.md,
  README.md, CONTRIBUTING.md, docs/project/WORKFLOWS.md,
  tests/integration/golden/README.md, docs/STATUS.md,
  docs/adr/ADR-0005-verification-tiers.md, docs/design/specs/panel.md,
  scripts/gates/landing-gate.sh, scripts/gates/panel-acceptance.sh and the
  landing-gate-pixels control; `--no-pixels` stays as an explicit skip when no
  runtime is available, no longer the handoff default.

## Tasks

- [x] Deploy current-tree assets to the runtime and record golden-status before.
- [x] Deliberate all-25 verified refresh (`golden-update --all`).
- [x] Full golden-sweep green on the refreshed baseline.
- [x] Fix `check_golden_fixtures.py` map gap for `src/ui/ui_radius.h`.
- [x] Update frozen-baseline docs/scripts/tests to live/refreshed.
- [x] Close #2585 after the refresh.

## Verification

- [x] Before: `make golden-status` -> 25 of 25 stale.
- [x] `make golden-update GOLDEN_UPDATE_ARGS='--all'` -> `screens: 25 recorded
      of 25 · 0 rejected · 0 could not run`; distinctness OK 25 screens.
- [x] After: `make golden-status` -> no screen stale.
- [x] `make golden-sweep --jobs 4` -> all 25 screens PASS (menu 104 px, others
      0 px over tolerance).
- [x] `python3 tests/unit/check_golden_fixtures.py` -> pass (previews, map,
      provenance, build-number screens).
- [x] `bash tests/unit/check_landing_gate_pixels.sh`,
      `bash tests/unit/check_panel_acceptance.sh`.
- [x] `python3 scripts/check-doc-index.py`, `bash scripts/check-context.sh`,
      `python3 scripts/check-docs-portable.py`, `bash scripts/check-chg-record.sh`.
- [x] `make edit-gate` and `make landing-gate` (pixels now live).

## Context sync

- [x] Yes — frozen-baseline policy text updated to live/refreshed; golden
      anchors and previews regenerated; `shared_infra` map gap closed.

## Notes

The refresh was performed once, from one runtime deployed from the current
tree; no per-screen drip-feed re-record preceded it.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
