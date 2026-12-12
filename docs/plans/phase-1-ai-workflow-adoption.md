---
type: doc
status: proposed
area: workflow
tags: [ai,agents,workflow,adoption,phase1]
---

# Plan: Phase 1 — AI Workflow Adoption

**Proposed** — Adopt the four Tier-1 practices from the AI workflow research (2026-10-11).
Describes the gap, the changes, and how success is measured.

## Goal

Raise AI-assisted throughput by making the loop reflexive: plan before generating, verify
in-loop, review every diff, and keep the branch protected — without building or maintaining
any orchestration infrastructure.

## Problem

Measured with `~/.config/opencode/keep/scorecard.sh` on this checkout (2026-10-11):

| # | Practice | Before | After |
|---|---|---|---|
| 1 | Spec-first (plan files) | ⚠️ 1 file (idle) | ✅ convention exercised |
| 2 | Plan tracked (dagr) | ✅ enabled | ✅ |
| 3 | Verification gate | ✅ `make pre-merge-check` | ✅ |
| 4 | CI hygiene | ⚠️ no `cancel-in-progress` | ✅ cancelled |
| 5 | Review tooling | ✅ reviewr | ✅ |
| 6 | reviewr step | ✅ available | ✅ |
| 7 | Harness engineering | ⚠️ flagged | ✅ **kept** (see below) |
| 8 | Parallel agents | ✅ 16 worktrees | ✅ |
| 9 | Skills | ✅ 35 | ✅ |
| 10 | Model routing | ✅ free default | ✅ |
| 11 | Small commits | ⚠️ 5.5 files/commit | — not addressed |
| 12 | Pre-push gate | ❌ none | ✅ installed |
| 13 | Agent visibility | ✅ radar | ✅ |

**Baseline: 8 pass / 4 warn / 1 fail.**

## Changes

1. **Pre-push hook** — the preserved `keep/pre-push` guard installed into this checkout's local
   git hooks directory (not tracked by git). Blocks force-push and deletion of
   `main`/`master`/`production`.
2. **CI concurrency** — `concurrency: {group: workflow-ref, cancel-in-progress: true}` in
   `.github/workflows/ci.yml`. PSPalatro is private, so Actions bills after the free
   allowance; stale runs were burning it.
3. **This plan document** — exercising the `docs/plans/` convention, indexed in
   `docs/README.md` in the same commit as `check-doc-index.py` requires.

## Explicitly NOT changed

**`AGENTS.md` was not trimmed.** The scorecard flags it at 241 lines against a ≤150 heuristic.
On reading it, that heuristic is wrong for this repo: the file encodes project-specific
enforcement rules — issue leases as a CAS primitive, the `github/main` vs local `main`
distinction, versioning-by-commit-count, golden anchors — genuine harness engineering rather
than generic instruction bloat. Trimming it would delete signal. The scorecard's row 7 needs
a signal-based measure (project-specific rules present) instead of a line count.

## Measurement

The audit lives outside this repository, in the machine-wide OpenCode config; run it against
this checkout and record the pass/warn/fail counts.

Re-run after two weeks. Target: 12+ pass, 0 fail. Row 11 (5.5 files/commit) is not addressed
here — it needs its own decision, as co-changed assets may make a single-digit figure normal
for this codebase.

## Risks

- The pre-push hook is local and untracked; it does not travel with the repo. A machine-wide
  hook now covers every fresh clone automatically, so no manual reinstall is needed for new
  checkouts.
- `cancel-in-progress` cancels superseded runs only; a genuinely failing run still reports.
