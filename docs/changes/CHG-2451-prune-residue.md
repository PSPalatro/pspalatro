---
type: doc
status: done
area: project
tags: [branch-reclamation, prune, 2451, 2433]
---

# CHG-2451-prune-residue

Issue: https://github.com/scotthawes/psp-latro/issues/2451

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

Ticket #2451 executes the residue prune under the #2448/#2452 corrected gate:
the citation guard judges the **whole** delete set, not each branch alone. The
#2433 branch-backlog survey (`research/branch-backlog`, pinned at `af75396d`)
classified 118 refs and left a 57-ref "ready to delete now" set, with 4 refs
held for human look, 46 citation-protected refs, 11 unlanded-phantom/keep refs
and 40 other residue rows. The provenance ticket #2450 has landed.

## Approach

- Re-measured the 57-ref ready set against the current remote from its recorded
  tips using the guarded script:
  `bash scripts/prune-stale-refs.sh --audit-set build/audit-set-2451-56.txt --apply`.
- The first dry-run covered all 57 and was **REFUSED** for one ref:
  the archived fixture ref was the last ref for a commit cited in
  `docs/changes/CHG-2433-prune-stale-refs.md`. That ref was removed from the
  delete set and kept; #3021 later amended the citation to the landed
  counterpart `acfdc1fb` (same patch-id) so the ref could be pruned.
- The remaining **56** passed the tip checks, lease grace check and whole-set
  citation guard, then were deleted by compare-and-swap (`--force-with-lease`
  per ref): **deleted=56, late_refused=0, unknown=0, failed=0**.
- Remote head count went from **218 to 162**.
- No ref named on the baseline was deleted: the guard refused the only held ref
  and judged the whole set OK. Dated audit records name branches that were
  already dropped in earlier batches; those rows stay historical.

## Tasks

- [x] Corrected whole-set gate applied; one held ref kept.
- [x] 56 safe refs deleted by CAS; remote heads 218 -> 162.
- [x] Residual classes recorded below for the remaining #2451 work.

## Residual (still open on #2451/#2433)

| Class | Refs | Disposition |
|---|---:|---|
| held by citation guard | 1 | `archive/agent-<id>/issue-2000` — last ref for a sha cited in CHG-2433 (patch-identical to landed `acfdc1fb`); citation amended in #3021 |
| held for human look (survey ⚠ <80% line overlap) | 4 | `feat/2095-branch-sweep-v2`, `fix/2294-deterministic-capture-clock`, `rescue/2-issue-1930`, `wt/1624-lease-push-400` |
| citation-protected from the 107-ref candidate set | 46 | named on the baseline (audit tables / CHGs / last-ref cited shas); decide citation policy vs. keep |
| unlanded / deliberate keep / live work | 11 | `archive/stale-backup-references`, `rescue/2109-blinds-draw-real-path-wip` retained; `feat/2532-wireframe-generator` obsolete (#2532 closed); 7 live/in-flight prototypes/tools; `move/public-tree` active |

## Verification

- [x] `scripts/prune-stale-refs.sh` dry-run: 57-ref set refuses 1 ref, nothing deleted.
- [x] `scripts/prune-stale-refs.sh --apply` on the 56-ref set: exit 0, summary
      `deleted=56 late_absent=0 late_refused=0 unknown=0 failed=0`.
- [x] `git ls-remote --heads origin | wc -l`: 218 -> 162.
- [x] `python3 scripts/check-doc-index.py`, `bash scripts/check-context.sh`,
      `python3 scripts/check-docs-portable.py`, `bash scripts/check-chg-record.sh`
- [x] `make edit-gate` and landing gate (`--no-pixels`) before handoff.

## Context sync

- [x] Dated audit rows stay true; no current doc points at a deleted branch as a
      live path (whole-set citation guard passed). No source/ownership change.

## Notes

Deleted refs (56), recorded for audit:

- `agent/c3-2058`
- `archive/agent-<id>/issue-1838`
- `archive/agent/d3-idle`
- `archive/agent/e-pool`
- `archive/chg1895-f4b`
- `archive/h2087`
- `archive/n2172`
- `archive/p2132`
- `archive/p2137`
- `archive/p2144`
- `archive/p2145`
- `archive/p2148`
- `archive/p2149`
- `archive/p2151`
- `archive/p2155`
- `archive/pr-2082`
- `archive/pr-2083`
- `archive/pr-2084`
- `archive/pr-2089`
- `archive/pr-2091`
- `archive/pr1882`
- `archive/pr1967`
- `archive/pr1972`
- `archive/pr1989`
- `archive/pr1995`
- `archive/pr2087`
- `archive/pr2087b`
- `archive/pr2118`
- `archive/pr2125`
- `archive/pr2127`
- `archive/r27`
- `archive/r45`
- `archive/r48`
- `archive/r97`
- `archive/rescue1495`
- `archive/test1984`
- `archive/x2132`
- `archive/x2137`
- `archive/y2132`
- `feat/2002-dispatch-settle`
- `fix/1971-lease-fixture`
- `fix/1997-golden-build-provenance`
- `fix/2008-chg-record-modified`
- `fix/2025-stale-report-actionable`
- `fix/2109-blinds-draw-real-path`
- `fix/2128-item-position-divide-guard`
- `issue/1965-chg-dup`
- `issue/1980-open-pr-guard`
- `issue/1988-lease-fixture`
- `rescue/1829-a2-diagnostic`
- `rescue/2-d2-pool`
- `rescue/2-issue-1917`
- `rescue/2-issue-1962`
- `rescue/2-shop-gaps`
- `rescue/2076-dispatch-control`
- `rescue/c3-2058-substage-capture`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
