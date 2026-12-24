---
type: doc
status: done
area: project
tags: [branch-reclamation, prune, 2451, 2433]
---

# CHG-3026-prune-guard-ok-residual

Issue: https://github.com/scotthawes/PSP-latro/issues/3026

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

Re-measured the 56 remaining non-claims/research refs against current `origin/main`
with `scripts/check-citation-guard.sh`. 42 are now guard-OK — the survey's
citation protection has shrunk since `af75396d` after the guard's name
normalisation fixes and the #3021/#3023 citation amendments.

Of those 42, 34 are landed residue with no deliberate keep, open issue, or active
worktree. The other 8 are kept: `rescue/2109-blinds-draw-real-path-wip`
(deliberate record from #2444), `tools/2613-export` (open #2613),
`legal/2618-counsel-package` (open #2618), and active worktree branches
`fix/2655-pack-overlay`, `fix/2806-pause-focus`,
`issue/2877-deck-preview-prototype`, `prototype/2612-landing`,
`prototype/2612-variants`.

## Approach

- Built the 34-ref audit set from the current live tips.
- Ran the whole-set citation guard and `prune-stale-refs.sh` dry-run
  (`would_delete=34 held=0 absent=0 refused=0 unauditable=0`), then `--apply`
  (CAS with per-ref `--force-with-lease`).

## Tasks

- [x] Re-measured all 56 remaining refs against current main.
- [x] Dry-run + apply the 34 guard-OK landed refs.
- [x] Remote heads 147 -> 113.

## Verification

- [x] Dry-run: `would_delete=34 held=0 absent=0 refused=0 unauditable=0`.
- [x] `--apply`: `deleted=34 late_absent=0 late_refused=0 unknown=0 failed=0`.
- [x] `git ls-remote --heads origin | wc -l`: 147 -> 113.
- [x] `python3 scripts/check-doc-index.py`, `bash scripts/check-context.sh`,
      `python3 scripts/check-docs-portable.py`, `bash scripts/check-chg-record.sh`.
- [x] `make edit-gate` and landing gate (`--no-pixels`) before handoff.

## Context sync

- [x] Dated audit rows stay true; whole-set citation guard passed. No
      source/ownership change.

## Notes

Deleted refs (34):

- `agent/g-1950`
- `archive/agent/c3-2104`
- `archive/ci/status-correction`
- `archive/docs/agents-md-hygiene`
- `archive/docs/claude-md`
- `archive/docs/glossary-and-visual-style-move`
- `archive/docs/openlore-research-index`
- `archive/docs/wikilink-gate`
- `archive/fix/1969-ci-header`
- `archive/fix/1981-dispatch-double-prompt`
- `archive/fix/2008-chg-record-modify`
- `archive/fix/2019-lease-stdin-probe`
- `archive/fix/2022-render-slots-13-16`
- `archive/fix/2024-input-zone-honours-arguments`
- `archive/fix/2032-blind-select-real-builder`
- `archive/fix/2036-util-cards-suit-rules`
- `archive/fix/2046-menu-subpage-input-handlers`
- `archive/fix/2047-capacity-rules`
- `archive/fix/2139-landed-symbol`
- `archive/fix/2158-issue-keyed-conflict-rule`
- `archive/issue/1063-bench-kit`
- `archive/issue/1501-well-sizing`
- `archive/issue/1509-burst-flow`
- `archive/issue/1537-bighit-attribution`
- `archive/issue/1545-boss-rules`
- `archive/issue/1551-chg-phases`
- `archive/issue/1930-reachability-baseline`
- `archive/pr/dispatch-phrase-scope`
- `fix/2008-clean`
- `fix/2115-qa-case-bash32`
- `issue/1536-dead-diff-path`
- `issue/1905-blind-panel-borders`
- `issue/1967-doc-sweep`
- `wt/1769-scoring-choreography`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
