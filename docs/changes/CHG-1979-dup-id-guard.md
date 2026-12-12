---
type: change
status: done
area: project
tags: [chg, docs, gate, changelog]
created: 2026-10-01
---

# CHG-1979-dup-id-guard

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

`docs/changes/INDEX.md` carried id **1545** on two records — `CHG-1545-boss-rule-parity.md`
and `CHG-1545-boss-rules.md`. It landed and nothing caught it. #1965 found the
duplicate, #1978 re-filed the audit as `CHG-1976`, and #1978's body deliberately left
the guard unnamed rather than folding one into a rename.

The reason it could not be caught is stated in the checker itself,
`scripts/check-chg-record.sh:13-14`:

> Branch-local by design: only the records and rows THIS branch adds are checked,
> so those historical duplicates do not make the gate red on main.

That scoping is correct for a pre-merge gate — it is what stops the historical
counter-numbered series (005/006/007/008) from making every branch red. But it also
means the rule can never see a duplicate that already landed, because it only ever
reads the diff.

`check-doc-index.py` already deduped the INDEX, keyed on `ref` — the record
**filename** — enforcing one row per record. The id is the thing that carries the
uniqueness rule (the id *is* the issue number), and the id was not deduped. Two
distinct invariants, one guarded:

| invariant | checked by | catches a landed duplicate? |
|---|---|---|
| one INDEX row per record file | `check-doc-index.py` 2b | no — it runs on the live corpus but keys on the file |
| one record per issue id | `check-chg-record.sh` rule 2, **branch-local** | **no** — a landed duplicate is not in any diff |

The second is the one that shipped.

## Approach

A second dedup pass in `check-doc-index.py`, which is already wired into
`pre-commit-checks.sh` and `pre-merge-check.sh` and already runs whole-repo. No new
script, no new hook, no new plumbing.

**The decision the issue left open.** Three options were offered — allowlist the
known ids, scope to non-archived, or a baseline file. The baseline won, with one
change from how it was sketched: the table is keyed by **id → exact set of
claimant filenames**, not by bare id. A bare-id allowlist would grandfather the
collision itself — once `005` is allowlisted, a *third* record under `005` passes
silently, which is the defect recurring. Comparing the set makes a grown or
changed claimant set a finding, and makes a shrunken one a pass, so a re-file
lands without anyone having to edit the table first.

**The table, measured from the corpus** (`GRANDFATHERED_IDS`):

| id | records | shape |
|---|---|---|
| 005 | `run-setup-layout` + `sprite-poc` | two distinct records — the original counter-numbered collision |
| 006 | `asset-pipeline-standardisation` + `shop-item-disappear` | same |
| 007 | `sprite-loop` + `joker-blank-squares` | same |
| 008 | `asset-storage-org` + `pause-overlay` | same |

Ids **001 and 003 are deliberately absent**, which corrects a premise in the issue.
It listed 001/003 among the ids to grandfather, on the grounds that they are
"archived". Measured: each is *one* record present in **both** `docs/changes/` and
`docs/changes/archived/` — a duplicate **filing**, not a contested id, so the id is
claimed once. Reading them as duplicates would be a false positive. The walk groups
by filename, so a record in two directories is one claimant and never reaches the
rule. Filing that duplication is separate work, named in the constant's comment.

**Read from files, not from rows.** The rule walks the corpus directory rather than
parsing INDEX rows, so a duplicate is caught even when no row names it, and even
when both files share one cell — which is how 005-008 are written
(`CHG-005-run-setup-layout.md / CHG-005-sprite-poc.md`). Rule 2b reads that cell as
a single key and cannot see the pair; the id rule does.

**One selftest case was reversed, and that is the substantive part of this change.**
`check_doc_index_selftest.sh` case 23 asserted the *opposite* — that two records
under one id are NOT a duplicate — justified by "one issue whose work lands in two
changes gets two records under one id by design", citing the 1545 pair as a
legitimate example on main. That premise is now false in the repo's own words:
#1965 called it a duplicate and #1978 re-filed it, and `CHG-1976`'s INDEX row says
"one issue holds one record … the id *is* the issue number". The case now asserts
the opposite, and additionally asserts that the **row** rule did *not* fire — so
tightening the id rule cannot be mistaken for loosening the filename rule. The old
rationale is kept as a comment above it, since a silently deleted case hides the
reversal.

Case 33 (a dated record naming a since-renamed document) was also renumbered from
id 1 to id 2: it added a second file under the fixture's existing id 1, which the
new rule correctly reports. That case is about record links, not ids.

## Tasks

- [x] `GRANDFATHERED_IDS` keyed by id → exact claimant set, entries measured from the corpus
- [x] Rule 2c in `check-doc-index.py`, reading corpus files
- [x] Selftest: 6 new cases (34-39), both directions
- [x] Reverse selftest case 23, with the reason kept on the record
- [x] Renumber selftest case 33's fixture id
- [x] Prove the new cases fail without the rule
- [x] `make test` green
- [x] `make pre-merge-check` green (or its one pre-existing failure named)

## Verification

- [x] Tests pass — `check_doc_index_selftest.sh`: **40 cases**, "each rule bites,
      the clean corpus passes", exit 0. Was 34 before this change.
- [x] **The new cases can fail.** With only the 2c rule body removed from
      `check-doc-index.py` and everything else intact, the selftest reports
      **8 of 40 failed** — every one of the new duplicate-id assertions plus the
      reversed case 23. The script was then restored and verified byte-identical
      to its pre-probe content (`open(...).read() == orig`, True). A check that
      cannot fail is the failure mode this project has hit repeatedly, so this is
      the load-bearing step.
- [x] **The rule is green on the real corpus** — `python3 scripts/check-doc-index.py`
      exits 0 on `github/main` with all four grandfathered sets matching exactly,
      which is what makes the table's precision load-bearing rather than decorative.
- [x] **Fault/revert cycle, measured on the live tree** (not only in the fixture),
      each restored with `git checkout` and the tree re-checked green after every one:

      | planted fault | verdict |
      |---|---|
      | `CHG-1545-second-claim.md` + its row — a new claim on a resolved id (the #1965 shape) | exit 1, `duplicate id: docs/changes has 2 records under id 1545` |
      | `CHG-005-third-claim.md` — a grandfathered id grows a third claimant | exit 1, `3 records under id 005` |
      | `CHG-1900-orphan-{a,b}.md`, no INDEX row at all | exit 1, `2 records under id 1900` |
      | `CHG-008-pause-overlay.md` removed — a re-file | exit 0, passes |

      The last row is the one that says the design is right: a re-file lands without
      a table edit, so the guard does not obstruct the fix it exists to encourage.
- [x] `make pre-merge-check` — see Notes.
- [ ] Build passes (`make clean && make`) — no C/H changed, so the PSP build is not
      exercised by this change; `make pre-merge-check` runs it anyway and its result
      is reported there.
- [ ] Visual verification — not a UI change.

## Context sync

- [x] No — internal gate change, no context update needed

## Notes

**`make pre-merge-check` is red on `github/main` for a reason unrelated to this
change**, and was already red when this branch was cut: `check-dispatch-leases`
fails because the `CLAIM_MSG_A` fixture in `tests/unit/check_dispatch_leases.py:68`
carries a real `expires_at` of `2026-10-01T05:01:37Z` and has now passed, so the
case asserting that lease is *live* cannot pass. It reproduces on a pristine
detached checkout of `b031b50f` with none of this branch's commits, and
`check_dispatch_leases.py` is not in this diff. Filed as **#1971**. Every other
step passes, including the clean PSP build, cppcheck, `make test` and the doc
corpus.

**Scoping note.** This adds a whole-corpus invariant to a gate that two
pre-commit paths run. The grandfathered table is therefore load-bearing on every
lane, not just on the change-record path: a record re-filed by any route has to
leave the table when the corpus stops holding the collision. That is stated at the
constant. If the table is ever edited to silence a finding rather than to record a
resolved collision, the rule is defeated and the selftest will not notice — which
is the honest limit of what a fixture can prove about someone's intent.

Not in scope, deliberately: filing the 001/003 duplicate *filings* (one record in
two directories). It is a real mess, it is a different defect from a contested id,
and the constant says so rather than leaving it to be rediscovered.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
