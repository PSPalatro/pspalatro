# Scripts Directory

This directory contains all build, deployment, analysis, and utility scripts for the PSPalatro project.

## Directory structure

| Directory | Purpose |
|-----------|---------|
| `scripts/` (root) | User-facing scripts and one-off utilities |
| `scripts/workflow/` | Session lifecycle: `post-fix.sh`, `integrate.sh`, `chg-new.sh` |

## Scripts at the root

The files at `scripts/` root are **user-facing** — they are run directly by developers:

- `scripts/bake_frames.c` — Frame-baking utility for sprite sheets
- `scripts/check-assets.sh` — Validate PSP asset constraints
- `scripts/check-chg-record.sh` — Validate the branch's change record: the id is the issue
  the branch serves, is unique against the mainline base, and reads the same in the filename,
  the record's H1 and the `INDEX.md` row. Called by `pre-merge-check.sh` as Step 0.
- `scripts/check-context.sh` — Validate that doc references resolve: `src/` files, line-count
  claims, asset/build directories, and retired paths (`src/generated/`). Scans
  `docs/*.md`, `docs/project/*.md` and `.maestro/playbooks/*.md`; dated records in
  `docs/changes/`, `docs/audit/`, `docs/roadmaps/` are exempt.
- `scripts/check-mainline-checkout.sh` — Judge this checkout's local `main` against the
  integration tip: fails (rc 1) when it is a different line, and reports a *missing* integration
  ref as MISSING (rc 3) rather than as "not an ancestor" (rc 1) — a missing ref and a diverged one
  must never read the same (#1559). Also `make check-mainline-checkout`; `session-start.sh` reports
  its verdict as a warning.
- `scripts/ppsspp-mcp-wrapper.sh` — PPSSPP MCP server launch wrapper: resolves the debugger
  port via `scripts/ppsspp-port.sh`, fails fast when PPSSPP isn't listening, then execs the
  pinned project-local `mcp-ppsspp` install
- `scripts/pre-merge-check.sh` — Pre-merge guardrail (build + unit tests)
- `scripts/pre-push-checks.sh` — The pre-push gate (#1639): the seconds-scale corpus
  invariants at the last local moment before a ref leaves the machine — the docs corpus
  (`check-doc-index.py`) and committed conflict markers
  (`check-conflict-markers.sh --head`), run in parallel, refused at `git push`. Skips a
  non-feature ref; escape `PSP_LATRO_SKIP_PRE_PUSH=1`. Run by `.githooks/pre-push`,
  installed by `scripts/install-hooks.sh`.
- `scripts/prune-stale-refs.sh` — Delete refs whose work is on main, by
  compare-and-swap (#2433). Takes an audit set of `<ref> <sha>` lines, re-reads the
  remote, refuses moved tips and young `claims/` leases, runs the citation guard on the
  whole set, and deletes nothing without `--apply`. Dry-run is the default.
- `scripts/repack_love.sh` — Repack Lua sources into `.love` archive
- `scripts/sandbox-run.sh` — Execute command inside sandbox worktree
- `scripts/remove_worktree.sh` — Guarded worktree cleanup that refuses the current directory (#2492)
- `scripts/dispatch_guard.py` — Refuse dispatch into a worktree with a live session (#2491)
- `scripts/prompt_agent.sh` — Guarded manual `herdr agent prompt` wrapper (#2491)
- `scripts/skill-audit.py` — Validate SKILL.md files
- `scripts/unpack_all_love.sh` — Extract Lua sources from `.love` archive
- `scripts/verify-fix-sha.sh` — Verify a fix cited in an issue is reachable from `main` before closing it

## Adding scripts

1. If the script is a build/deploy/analysis tool → put it in the appropriate `scripts/<category>/` subdirectory
2. If the script is a one-off user-facing utility → put it at `scripts/` root
3. If the script replaces or duplicates an existing one → consolidate, don't fork

## Cross-references

- **Build system:** `Makefile` (root)
- **Tools:** `tools/` — heavier dev tools that don't fit in scripts
- **Deployment:** `docs/DEPLOYMENT_SCRIPTS_QUICK_REFERENCE.md`
