---
type: change
status: archived
area: build
tags: [chg, reconcile,isolation,line]
created: |
---

# CHG-1315-reconcile-isolation-line

| Field | Value |
|-------|-------|
| Owner | build agent |
| Created | 2026-09-11 |
| Base | `github/main` @ `285c3429` (split-era base `891990e9`) |
| Serves | #1315 (reconciliation), #1316 (DISC_ID), #1317 (src/generated) |

## Context

`project-isolation/psp-self-contained` split from mainline at `aa744bf5`
(2026-08-15) and accumulated **44 commits** while `github/main` advanced
**509 commits** (245 non-merge) over the same window. Both lines independently
"fixed" the same gaps, which is why they could not merge cleanly: a trial merge
off main produced **47 conflicts** — 32 both-edited (UU), 12 deleted-here /
edited-there (UD), 3 both-added (AA).

#1315 named two prerequisites before any merge: the incompatible `DISC_ID`
schemes (#1316) and `src/generated/` tracking (#1317).

## Resolution policy

The merge is biased to mainline so it cannot silently revert main's work:

- **main is the trunk of record.** Every conflicting path was baselined to main's
  content, then this line's deltas re-applied only where main provably lacks them.
- **Nothing is removed from main by side effect.** The 142 files this line
  deleted (126 `.opencode/` + 16 others: the agent-workflow scripts, `.openlore/`,
  three doc screenshots, `test_example.c`) were restored to main's content. main's
  agent platform is live and was still being extended; the platform's removal was
  an isolation-line decision that main never took, and is not made here.
- **Per-issue adjudication by content, not commit message.** A missing issue
  reference in main's log proves nothing, so each fix was checked against main's
  actual code.

## What main already had (not re-ported)

main fixed these itself, each by its own commit, verified by `git log --grep` and
by the code: **#1054, #1058, #1059, #1067, #1068, #1069, #1070, #1072,
#1074–#1078, #1252**. Also already present: the `#1279`/`#1280` test files
byte-identical, `test_shop_screen` wiring, and the #1071 profile-name NUL and
`#1067` `double current_xmult`.

`src/generated/` (#1317) is **already converged** — 0 files on both lines (main
deleted the 48 retired carrays via CHG-020 / #1347). No action needed.

## What lands (the net contribution of the 44 commits)

- **`src/ui/ui_menu.c`** — main hardcoded `ui_label("v0.13", …)` while its own
  EBOOT read `v0.14.2`. The label now derives from `VERSION_SHORT` plus the
  compile-time stamp.
- **`src/draw_ui.c`** — splash read `"v0.11 PSP Port"` (the *upstream* Balatro
  version, not this build) at :756. Now `VERSION_SHORT " - Balatro v0.11"`, so the
  build version leads and the upstream credit is retained.
- **`Makefile`** — the VERSION-file scheme grafted onto main's Makefile:
  `VERSION_BASE/TAG/HASH/BRANCH`, `GIT_VERSION`, `VERSION_SHORT`,
  `PSP_EBOOT_TITLE`, plus `make version` and `make bump` and the fail-closed
  malformed-integer guard. main's `GIT_SHORT_HASH` is retained (referenced in 4
  places outside the block). This **supersedes CHG-1362's** `git describe | sed`
  title chain; #1362's actual requirement — a correct, non-doubled title — holds
  by construction, and `DISC_VERSION` now carries the build string.
- **`VERSION`** — `2456`, continuing main's history rather than the isolation line's
  `1939`. The value is deliberately the commit count **main will have once this
  lands** (main 2409 + 46 branch commits + the merge commit), not the branch tip's
  2455. That distinction matters because `make bump` only ever adds 1: an
  un-absorbed merge commit would leave `VERSION` permanently one behind the count
  with no way to catch up. Absorbed here, the two stay aligned from now on.
- **`src/save.c`** — main's `save.c` hardcoded `"ms0:/PSP/SAVEDATA/PSPALATRO/"`
  while main's own `save.h:19` derives `SAVE_PATH` from `DISC_ID`, so main's
  per-worktree `DISC_ID` was dead on the save path and parallel worktrees
  collided. Now includes `save.h`. This is the #1316 reconciliation: main's
  auto-derivation wins, and the hardcoded duplicate goes.
- **`src/graphics.c`** — **#1277**: both 8-way shadow offset tables (`:1213`,
  `:1229`) reduced to 4-way cardinal; diagonals are invisible at 480x272.
  main had *two* 8-way tables; this line's commit had changed only one.
- **`tests/unit/Makefile`** — **#1253**: `IG_SRCS`/`IG_TARGET` wired for
  `test_ingame_screen`, which main ships (130 lines) but never built.
- **`src/events_actions_shop_buy.c`** — `joker_count > 0` guard before the
  buy path (underflow when the last joker is bought).
- **`src/save_run.c`** — `triggered` read as a raw byte; main's `!= 0` coercion
  still *loads* the invalid `_Bool`, which is the UBSan trigger itself.
- **`src/ui/ui_builders.c`** — **#1059**: `'?'` for undiscovered vouchers and
  boosters in the collection grid; main only did this for jokers (`cat == 0`).
- **`scripts/import-github-issues.sh`** — **new file (166 lines)**, imports open
  GitHub issues into the psp-latro kanban board. Additive tooling this line carried,
  *not* a fix: landed so the work is not lost, and named here as such rather than
  passed off as a targeted fix like the entries above.
- **docs/scripts** — the #1054 codebase-health snapshot (`docs/audit/`), the
  `REVIEW_CHECKLIST.md` and `design/animation-timing.md` splash rows, the
  `src/save_run.c` hot-path exclusion in `semgrep-rules/no-malloc-free-hot-path.yml`,
  and `scripts/gen-textures.sh`.

## Main content preserved (silent-loss guard)

Several files merged *cleanly* while this line deleted parts of them in
regions main had edited separately, so git applied the deletions as a side
effect rather than as a conflict. Those were found by auditing every removed
line in the merge and reverting to main's version wherever the removal was not
one of the targeted fixes above:

- **`CONTRIBUTING.md`** — this line deleted the **copyrighted-assets / DMCA
  policy** section and the platform-setup section; both are restored. Losing the
  DMCA section is exactly the kind of change a merge must never make by accident.
- **`README.md`** — the architecture-reference section was being dropped; also
  its replacement pointed at `docs/roadmaps/v1.5.md`, which main does not have.
- **`.github/workflows/ci.yml`** — main documents that the headless PPSSPP smoke
  is deliberately *not* in the PR gate's `needs:` (emulator-version quirks make it
  flaky); this line's `psp-boot-smoke` job (#gap 4) is therefore not landed here.
- **`scripts/audit-screenshot.sh`** — this line rewrites main's lines to add
  `SUB=`; the case set is identical (14 either side) but the rewrite is not a fix.
- **`scripts/semgrep-check.sh`** — comment-only change; main's stands.

## Deliberately not ported (flagged, not silent)

- **`debug_log` family (#1068).** Both lines split it, differently: main into
  `debug_log.c`(core) / `debug_log_cats.c` / `debug_log_render.c`; this line into
  `debug_log.c` / `debug_log_core.c` / `debug_log_snapshot.c`. They are
  mutually-exclusive designs — taking both would duplicate the ring-buffer and
  `g_dbg` symbols. main's is kept and this line's two files are not added.
- **#1278** (cache price/count labels in `draw_gameplay.c`). main rewrote that
  file independently (+153/-43); re-applying an 82-line cache onto the rewrite is
  a change that needs its own review and test run. Left for its own PR.
- **`events_score.c` (#1072 P1).** main performed the same god-function split
  (`ec17b69c`); this line's variant is not ported.
- **`src/hal/hal_power.h` (#1076).** main's readback API is
  `hal_power_clock hal_power_get_clock(void)`; this line's is
  `void hal_power_get_clock(int *, int *, int *)`. Same symbol, incompatible
  types — keeping both fails the build (`conflicting types`), so main's
  struct-returning API stands and every caller on main already uses it.

## Verification

All verified on the merged tree (base `github/main` @ `891990e9`, then re-merged with
`285c3429` / PR #1364 mid-flight; the only file both sides touched was `INDEX.md`, and
both rows are kept).

- [x] `make pre-merge-check` — **all checks pass, exit 0**: `check-chg-record.sh`,
      `check-context.sh`, `check-assets.sh`, `check-textures`, `check-reachability`,
      `make clean && make`, `cppcheck`, `make test`, memory budget
      (13406 KB free, budget 11776 KB). Step 0c prints an informational warning about
      stale `origin/*` branches (`poles-updates`, `saracens`, and this line); it is not
      a failure and the gate still exits 0 — it also fires on main.
- [x] Host tests: **76 PASS / 0 FAIL**.
- [x] `make version` — build number / tag / commit / build string / EBOOT title all
      report `v2455` at the pre-merge tip (the `VERSION` bullet explains the
      restamp to `2456` that the merge commit requires).
- [x] EBOOT title read back from the built binary: `PSPalatro v2455`,
      `DISC_VERSION=v2455_ddc6d93e`, menu + splash `v2455`.
- [x] `bash scripts/check-chg-record.sh` — PASS.
- [x] `make golden-test` — **5/5 PASS** (menu, title, blinds, ingame, shop). The menu
      and title goldens do render the old strings (`v0.13` and `v0.11 PSP Port`), so
      both frames move: **menu 17 px** (`pixel_ratio_over_tolerance` 0.00013 — the
      version label) and **title 188 px** (0.00144 — the longer splash string).
      `blinds`, `ingame` and `shop` are pixel-identical (0 px). All are inside
      tolerance, so **no golden regeneration is required**. The harness compares frame
      pixels; `game_build` is recorded as provenance only, never compared.
- [x] `VERSION` alignment: built and read back as `v2455` at the pre-merge tip
      (2455 commits), then restamped to `2456` so that on `main`
      `VERSION` == `git rev-list --count HEAD` == 2456 once the merge commit lands.

## Checklist

- [x] `make pre-merge-check` passes locally (clean build + unit tests)
- [x] C and Lua linters show no new errors (cppcheck + semgrep run inside the gate)
- [x] Assets unchanged — no repack required
- [x] No third-party binary changes: this line's vendored `mcp-ppsspp-0.2.0.tgz` was
      deliberately **not** landed (only this line's `.gitignore`/`ppsspp-debug.cjs`
      referenced it, and both resolve to main's versions, leaving it an orphan)
- [x] Changelog entry — this record
- [x] Version bumped / introduced — `VERSION` file added, set to `2456` (it absorbs
      the merge commit; see the `VERSION` bullet)
- [x] Emulator smoke test — the golden suite boots headless PPSSPP across 5 screens

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
