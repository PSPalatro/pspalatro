---
type: doc
status: done
area: project
tags: [branch-reclamation, 2451, 2433, dispositions]
---

# CHG-3028-residual-ref-dispositions

Issue: https://github.com/scotthawes/psp-latro/issues/3028

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

Final residual walk for #2451 under the #2448/#2452 corrected gate. The prune
batches recorded in CHG-2451-prune-residue (#3014), CHG-3015-prune-merged
(#3016), CHG-3017-prune-closed-drafts (#3018), CHG-3021/CHG-3023 (#3022/#3024/#3025)
and CHG-3026-prune-guard-ok-residual (#3027) took remote heads from **218 to 113**.
Every remaining non-`claims/`, non-`research/` ref is listed below with a recorded
disposition; no ref is left unclassified.

## Approach

- Re-measured the remaining refs against `origin/main` with
  `scripts/check-citation-guard.sh`.
- Pruned every landed ref whose guard check was OK unless it had a keep reason
  (34 in #3026, plus the earlier batches).
- Recorded KEEP decisions for the 8 guard-OK kept refs and the 14 guard-protected
  refs, with the reason each is retained. Numbered audit rows stay true; the kept
  refs remain their citation referents, so no dated record dangles.

## Tasks

- [x] Corrected whole-set gate applied; live counts measured and recorded.
- [x] Safe sets deleted by guarded CAS; remote heads 218 -> 162 -> 152 -> 148 -> 147 -> 113.
- [x] Residual walked one ref at a time; KEEP decisions recorded below.
- [x] Citations handled: the issue-2000 citation was amended to the landed counterpart
      (`acfdc1fb`, #3021/#3023); remaining citations are retained via their KEEP refs.

## Residual dispositions (22 refs)

### Kept despite guard OK (8)

| Ref | Disposition | Reason |
|---|---|---|
| `rescue/2109-blinds-draw-real-path-wip` | KEEP | deliberate record from #2444 — main cannot reproduce its clang-format pass |
| `tools/2613-export` | KEEP | open #2613 live branch |
| `legal/2618-counsel-package` | KEEP | open #2618 live branch |
| `fix/2655-pack-overlay` | KEEP | active local worktree; content also landed in #2735 |
| `fix/2806-pause-focus` | KEEP | active local worktree; content landed via #2904 |
| `issue/2877-deck-preview-prototype` | KEEP | active local worktree |
| `prototype/2612-landing` | KEEP | active local worktree |
| `prototype/2612-variants` | KEEP | active local worktree |

### Guard-protected, kept as citation or provenance referents (14)

| Ref | Disposition | Reason |
|---|---|---|
| `archive/fix-1953-rail-clang-format` | KEEP | named in dated audit tables `UNMERGED-BRANCH-TRIAGE-2026-10` and `branch-reclamation-2026-10-11`; patch landed |
| `archive/fix/2157-suite-erosion-guard` | KEEP | last ref for cited `fac57fd5` (CHG-2446, CHG-2433) and named in CHG-2446/check_suite_erosion; guard landed via #2446/#2447 |
| `archive/issue/1511-golden-fixtures` | KEEP | last ref for cited `f218e634` used as the example build string in `docs/qa/bench-log-template.md`; patch landed |
| `archive/issue/boss-rule-parity` | KEEP | named in the dated CHG-1965 audit row; patch landed |
| `archive/pr-2078` | KEEP | named in the merge-control fixture notes (`branch_reclamation_control.py`); merged PR residue |
| `archive/pr-2086` | KEEP | named in CHG-2407 and the merge-control fixture notes; merged PR residue |
| `archive/stale-backup-references` | KEEP | deliberate #2439 archive; also last ref for cited `28878d2b` in CHG-2441 |
| `archive/w-1966` | KEEP | named in dated audit `branch-reclamation-2026-10-11`; patch landed |
| `prototype/2609-guard` | KEEP | unique prototype commit for closed #2609, named as the `--rules-ref` example in CHG-2613-export-public-tree |
| `prototype/2617-not-recorded` | KEEP | unique prototype commit for closed #2617, named in CHG-2617-not-recorded-wiring |
| `rescue/2112-nested-worktree-check-wip` | KEEP | preservation commit cited as `8739002860` (CHG-2112, CHG-2450); provenance landed in #2456 |
| `rescue/2114-feature-parity-wip` | KEEP | preservation commit cited as `b6b588ebc2` (CHG-2114, CHG-2450); provenance landed in #2456 |
| `rescue/2128-item-position-divide-guard-wip` | KEEP | preservation commit cited as `24d4d63a57` (CHG-2128, CHG-2450); provenance landed in #2456 |
| `w-1990` | KEEP | preservation commit cited as `c80517f94e` (branch-reclamation-2026-10-11, CHG-2450); provenance landed in #2456 |

`claims/*` and `research/*` are excluded classes covered by #2622/#2614; `deploy/latest`
is the active deploy pointer; `main` is the baseline.

## Verification

- [x] `scripts/check-citation-guard.sh` run against every remaining ref; 42 OK, 14 protected as tabled above.
- [x] `git ls-remote --heads origin | wc -l`: 113 after #3027.
- [x] `python3 scripts/check-doc-index.py`, `bash scripts/check-context.sh`,
      `python3 scripts/check-docs-portable.py`, `bash scripts/check-chg-record.sh`.
- [x] `make edit-gate` and landing gate (`--no-pixels`) before handoff.

## Context sync

- [x] Dated audit rows stay true (their named refs are kept); no source/ownership change.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
