---
type: doc
status: done
area: project
tags: [tooling, workflow, retrospective]
---

# Plan: #2957 — retro environment guards

**Current** — implemented for #2957; once landed it is the record of the decision.
**Issue:** [#2957](https://github.com/scotthawes/PSP-latro/issues/2957)

## Goal

Apply the small environment and guard fixes from the card-effect sweep session
retrospective: make the Python requirement visible before gates fail, make the
fast pre-commit baseline green on `main`, provision gitignored derived assets in
fresh worktrees, and make the documented `gh-safe-close` pointer resolve.

## Changes

1. **Python environment preflight** — `scripts/check-python-env.sh` verifies
   Python 3.11+ and Pillow; `scripts/gates/edit-gate.sh` runs it before reading
   the path map, so an older `python3` fails with an actionable message instead
   of `tomllib`/`PIL` errors later. Documented in `AGENTS.md` and
   `docs/project/WORKFLOWS.md`.
2. **Green fast pre-commit baseline** — scrubbed the three legacy docs paths
   that failed `check-docs-portable`, regenerated `docs/STATUS.md`, fixed the
   `draw_core.c` citation drifted by #2956 so `check-doc-index` passes, and
   updated `scripts/check-boot-order.py` for #2956's archive-loaded fonts
   (`graphics_init` before `archive_open`; `game_init_draw_load_fonts` after it;
   loading text still guarded). When `semgrep` is not installed the local fast
   lane skips only the semgrep rule with a warning while still enforcing
   `scripts/semgrep-check.sh --main-c-only` for the `src/main.c` coordination
   gate; the full semgrep script still exits 2 when semgrep is missing. Added
   both fallback cases to `tests/unit/check_main_c_protection.sh`.
3. **Worktree derived assets** — `scripts/worktree-assets.sh` and
   `make worktree-assets` provision the gitignored 20-file derived set from the
   primary checkout when available, otherwise derive it from
   `~/.balatro-ref/game.love` / `LOVE_ARCHIVE`, then verify the pinned hashes.
   `check-derived-assets.sh` now names the target; `AGENTS.md` and
   `docs/project/WORKFLOWS.md` point to it.
4. **`gh-safe-close` pointer** — added `scripts/gh-safe-close.sh`, a repo-local
   wrapper for the OpenCode config helper (`PSP_LATRO_GH_SAFE_CLOSE` overrides
   its path), so the documented command resolves from a checkout.

## Verification approach

- Shell selftests for the modified guard scripts:
  `check_main_c_protection.sh`, `check_hook_fast_lane.sh`,
  `check_docs_portable.sh`, `check_doc_status_selftest.sh` and
  `check_asset_derivation_selftest.py`.
- Pre-commit fast lane passes on this branch without
  `PSP_LATRO_SKIP_FAST=1`.
- `make edit-gate`, `check-doc-index.py`, `check-docs-portable.py`,
  `doc-status.py --check`, `check-context.sh`, `check-chg-record.sh` and
  `gen_path_map.py --check`.
- Manual positive/negative checks for `check-python-env.sh` and
  `worktree-assets.sh`.

## Record

- Change record: `docs/changes/CHG-2957-retro-environment-guards.md`.
