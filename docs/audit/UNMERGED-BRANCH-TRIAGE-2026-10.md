# Unmerged-branch triage — 2026-10-01

49 branches carry commits absent from `github/main`. Only 3 had open PRs.

## Method, and one correction

The first pass classified a branch as residue when `main` had touched none of the
files it changed. **That heuristic is wrong** and it was discarded: blob comparison
showed all five candidates differ from `main` on every file. Two concrete cases:

- `issue/1967-doc-sweep` looked like a duplicate of `main`'s #1963 sweep, but #1963
  swept `docs/changes/` while this branch sweeps 67 files *outside* it. Both needed.
- `docs/repo-health-plan` is a plan document, not code — content differing from
  `main` is expected, and whether its findings are still open is a separate question.

So every row below is LIVE work. The question is not *whether* to keep them but
which are still wanted.

## The real bottleneck

| Branch | Commits | Files | Newest | Note |
|---|---|---|---|---|
| `chore/agent-dispatch-tooling` | 8 | 8 | 2026-10-01 |  |
| `fix/dispatch-phrase-scope` | 8 | 8 | 2026-10-01 |  |
| `verify-1951` | 4 | 7 | 2026-10-01 |  |
| `worktree/rapid-meadow-ff6e` | 4 | 9 | 2026-09-17 |  |
| `agent/c2-pool` | 3 | 4 | 2026-10-01 |  |
| `agent/g-pool` | 3 | 7 | 2026-10-01 |  |
| `docs/ci-gate` | 3 | 4 | 2026-09-28 |  |
| `docs/table-row-repair` | 3 | 7 | 2026-09-28 |  |
| `hermes/<dispatch>` | 3 | 8 | 2026-09-17 |  |
| `issue/1905-blind-panel-borders` | 3 | 4 | 2026-10-01 |  |
| `agent/a-pool` | 2 | 5 | 2026-10-01 |  |
| `agent/d2-pool` | 2 | 4 | 2026-10-01 |  |
| `agent/g-1950` | 2 | 4 | 2026-10-01 |  |
| `docs/retire-research-corpus` | 2 | 24 | 2026-09-28 |  |
| `docs/table-structure-check` | 2 | 4 | 2026-09-28 |  |
| `issue/1521-drawwork` | 2 | 9 | 2026-09-17 |  |
| `issue/1525-cashout-fill-invariant` | 2 | 4 | 2026-09-17 |  |
| `issue/1818-blind-select-duplicate-buttons` | 2 | 6 | 2026-09-27 |  |
| `issue/1829-sfx-fan-probe` | 2 | 5 | 2026-10-01 | blob-compare: content differs from main (initial heuristic was wrong) |
| `issue/1930-shop-builder-test` | 2 | 4 | 2026-09-30 |  |
| `issue/1939-guard-rename` | 2 | 3 | 2026-10-01 |  |
| `<agent>/issue-1838` | 1 | 3 | 2026-10-01 |  |
| `<agent>/issue-1954` | 1 | 3 | 2026-10-01 |  |
| `<agent>/issue-1962` | 1 | 40 | 2026-10-01 |  |
| `docs/agents-md-hygiene` | 1 | 6 | 2026-09-28 |  |
| `docs/claude-md` | 1 | 1 | 2026-09-28 |  |
| `docs/glossary-and-visual-style-move` | 1 | 14 | 2026-09-28 |  |
| `docs/openlore-research-index` | 1 | 2 | 2026-09-28 |  |
| `docs/repo-health-plan` | 1 | 2 | 2026-09-28 | blob-compare: content differs from main (initial heuristic was wrong) |
| `docs/wikilink-gate` | 1 | 4 | 2026-09-28 |  |
| `fix-1953-rail-clang-format` | 1 | 1 | 2026-10-01 | blob-compare: content differs from main (initial heuristic was wrong) |
| `issue/1063-bench-kit` | 1 | 6 | 2026-09-17 |  |
| `issue/1302-disc-id-collision` | 1 | 5 | 2026-09-10 |  |
| `issue/1479-sequence-goldens` | 1 | 9 | 2026-09-17 |  |
| `issue/1501-well-sizing` | 1 | 2 | 2026-09-17 |  |
| `issue/1509-burst-flow` | 1 | 7 | 2026-09-17 |  |
| `issue/1511-golden-fixtures` | 1 | 5 | 2026-09-17 |  |
| `issue/1536-dead-diff-path` | 1 | 8 | 2026-09-18 |  |
| `issue/1537-bighit-attribution` | 1 | 4 | 2026-09-17 |  |
| `issue/1545-boss-rules` | 1 | 5 | 2026-09-18 |  |
| `issue/1551-chg-phases` | 1 | 4 | 2026-09-18 |  |
| `issue/1681-blind-dim` | 1 | 6 | 2026-09-21 |  |
| `issue/1930-reachability-baseline` | 1 | 3 | 2026-09-29 |  |
| `issue/1967-doc-sweep` | 1 | 40 | 2026-10-01 | blob-compare: content differs from main (initial heuristic was wrong) |
| `issue/boss-rule-parity` | 1 | 3 | 2026-09-18 |  |
| `pr/1747-shop-golden-preview` | 1 | 4 | 2026-09-21 |  |
| `pr/dispatch-phrase-scope` | 1 | 3 | 2026-10-01 |  |
| `worktree/clear-harbor-5aa2` | 1 | 8 | 2026-10-01 | this branch — PR #1973, in flight |
| `wt/1769-scoring-choreography` | 1 | 1 | 2026-09-28 |  |

## Recommendation

This is a human-judgement queue — which of these are still wanted, which are
superseded, which are residue — and it cannot be automated. The cheapest useful
cut: the 10 `docs/*` branches are plan and index documents whose findings have
been getting fixed one at a time by unrelated PRs, so several have likely
converged on being wrong. A plan whose findings are already fixed is *wrong to
merge*: it would add a second document contradicting the tree.

**Do not delete any of these branches without reading it first.** A branch whose
code is superseded can still hold the only record of a measurement nobody else
captured.
