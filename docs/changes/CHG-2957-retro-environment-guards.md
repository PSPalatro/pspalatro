---
type: doc
status: done
area: project
tags: [tooling, workflow, retrospective]
---

# CHG-2957-retro-environment-guards

Issue: https://github.com/scotthawes/PSP-latro/issues/2957

| Field | Value |
|-------|-------|
| Created | 2026-12-21 |
| Last updated | 2026-12-21 |
| Owner | build agent |

## Context

Retro of the card-effect sweep and hardware upload session found recurring
environment friction:

- `python3` resolved to 3.9.6 while the edit gate and asset pipeline need
  Python 3.11+ / Pillow (`tomllib`, `PIL`).
- The pre-commit fast lane was permanently red on `main`: missing `semgrep`,
  three legacy docs paths failing `check-docs-portable`, stale `docs/STATUS.md`,
  a drifted `docs/card_rendering.md` citation from #2956, and a
  `check-boot-order.py` rule that still required archive-loaded fonts to run
  before `archive_open()`.
- Fresh worktrees lacked the gitignored game-derived asset set, so the first
  `edit-gate` failed in the build until files were copied from the primary
  checkout.
- The global `AGENTS.md` `gh-safe-close.sh` pointer named `scripts/…`, which
  did not exist in the repo.

## Approach

- Add `scripts/check-python-env.sh` and run it at the start of
  `scripts/gates/edit-gate.sh`; document Python 3.11+ / Pillow in `AGENTS.md`
  and `docs/project/WORKFLOWS.md`.
- Scrub the three docs with `tools/scrub_docs.py`, regenerate `docs/STATUS.md`
  against the canonical `origin/main` (removing a stale orphan
  `refs/remotes/github/main` in this checkout), correct the `draw_core.c`
  citation, and update `check-boot-order.py` for #2956's archive-loaded fonts
  (display before archive, fonts after archive, loading text guarded).
- Add `--main-c-only` to `scripts/semgrep-check.sh`; in
  `scripts/pre-commit-checks.sh` use it when `semgrep` is not installed, so
  the local lane skips the semgrep rule with a warning while keeping the
  `src/main.c` coordination gate hard. The full script still fails closed
  without semgrep.
- Add `scripts/worktree-assets.sh` / `make worktree-assets`, update
  `check-derived-assets.sh` guidance, and point `AGENTS.md` /
  `docs/project/WORKFLOWS.md` at it. Also record the known pre-existing
  `test_subpage_chrome` failure.
- Add `scripts/gh-safe-close.sh` as a repo-local wrapper for the OpenCode
  config helper.

## Tasks

- [x] Add Python preflight and wire it into `edit-gate`.
- [x] Make docs/status/semgrep fast-lane baseline green on `main`.
- [x] Add worktree derived-assets provisioning target and docs.
- [x] Add repo-local `gh-safe-close.sh` wrapper.
- [x] Extend `check_main_c_protection.sh` for the no-semgrep fallback.

## Verification

- [x] `check_main_c_protection.sh` (9 cases), `check_hook_fast_lane.sh`,
      `check_docs_portable.sh`, `check_doc_status_selftest.sh` (10 cases) and
      `check_asset_derivation_selftest.py` pass.
- [x] Pre-commit fast lane passes without `PSP_LATRO_SKIP_FAST=1` once these
      changes are staged (all hard checks pass; semgrep row skips because no
      C/H files are staged, and `--main-c-only` is covered by
      `check_main_c_protection.sh`).
- [x] `make edit-gate` passes with Python 3.12 on PATH (build ok, 0 suites,
      27s of 180s); without it, the preflight exits 2 with the actionable
      message. `check-python-env.sh` passes on 3.12 + Pillow and fails clearly
      on 3.9.6.
- [x] `check-doc-index.py` (179 documents), `check-docs-portable.py`,
      `doc-status.py --check`, `check-context.sh`, `check-chg-record.sh`
      and `gen_path_map.py --check` pass.
- [x] `worktree-assets` copy path tested after moving the derived directories
      out: it copied them from the primary checkout and verified all 20 pinned
      hashes; `gh-safe-close.sh --help` reaches the global helper.

## Context sync

- [x] No — change is tooling/workflow only; ran `bash scripts/check-context.sh`.

## Notes

The repo-side guard is in place; on a host shell where `python3` is older than
3.11, put Python 3.12 first on `PATH` (see `scripts/check-python-env.sh` output).
The `test_subpage_chrome` failure (`headers == 5`, `test_subpage_chrome.c:272`)
is known pre-existing main debt and now documented in `WORKFLOWS.md`/`AGENTS.md`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
