---
type: doc
status: done
area: project
tags: [chg, docs, tooling]
---

# CHG-2221-citation-audit

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-11 |
| Last updated | 2026-10-11 |
| Owner | build agent |

## Context

`check-doc-index.py` rule 6 asserts a cited line falls *inside* the file. It cannot
see a citation pointing at the wrong line in the right file — and the corpus has
plenty. Measured while building the card-system diagrams: 9 of 13 hand-written
citations were wrong, `docs/card_rendering.md` cites `draw_card()` at
`src/card_render.c:59` when it is at `:234`, and 24 citations point at nothing at
all (#2221).

## Approach

`tools/audit_citations.py` — read-only, no dependencies, walks every markdown file
in the tree and resolves each `file:line` citation against the source it names.

Verdicts: `ok` (the named symbol is on that line), `DRIFT` (it is in the file but
not on that line), `OUT-OF-RANGE`, `MISSING`, and `no-claim` (nothing checkable —
prose like "(util_boss.c:40-45 names)" where the trailing word describes the range).

**`no-claim` is 1,626 of 1,704 citations and is not a pass.** It is the set the
method cannot check, listed so the size of the unknown is visible rather than
implied to be zero.

The claim extractor is deliberately strict. The first run took any identifier
within 90 characters, which reached back into earlier sentences — "re-`nm` the
deployed ELF" became the claim for a citation 80 characters away, and
"(:163-168 windows" claimed `window`. 28 characters, and the identifier must be
the last thing before the citation allowing only backticks, `()` and whitespace.

## Result — the measured baseline

| verdict | count |
|---|---|
| ok | 6 |
| DRIFT | 48 (≈9 real symbol moves; the rest are prose colliding with identifiers) |
| OUT-OF-RANGE | 15 |
| MISSING | 9 |
| no-claim | 1,626 |

So 24 citations point at nothing, and ~9 real symbols have moved. The audit also
caught one in its own author's work: `CHG-2216` cited
a path under `src/` that does not exist; the file is
`tests/unit/test_game_shop.c`. Fixed here.

## Tasks

- [x] Walk the corpus and classify every citation
- [x] Report the baseline so drift is measurable rather than unknown
- [x] Fix the bad path in CHG-2216 the audit found
- [x] Repair the 24 (#2221) — adjudicated every baselined row; 27/29 were prose
      mis-claims, tightened the extractor, baseline regenerated 29 → 2
- [x] Make the gate assert the same property (#2222) — rule 6b plus the
      staged CLAIM_BASELINE, now holding only the 2 rows that still fire

## Extractor fix (follow-up to this audit)

Adjudicated all 29 baselined rows against their citing sentences: 22 came from
the "identifier immediately followed by `(`" rule, where the paren belongs to the
citation itself ("the scored row is arranged (events_score.c:233)"); 2 from the
bare-adjacent rule ("because (src/screen/shop.c:128)"); 3 were stale rows the
current extractor never claims (remnants of the older 90-char window); 2 are
backticked claims on lines that do not hold them, in dated docs that cannot be
edited.

The fix: the closing paren is now required, and the bare-adjacent rule is gone,
in both `tools/audit_citations.py` and the gate's mirrored `_cited_claim`, so
the two agree by construction. The same edit exposed that the gate's copy read
`\x08` (a literal backspace) where `\b` belongs, so its two non-backticked rules
silently never fired.

Regenerated with `tools/make_citation_baseline.py`: 29 rows become the 2 that
still fire. Verified the audit's DRIFT output equals the baseline file
byte-for-byte, the gate stays green, and the freshness target passes.

## Verification

- [x] `python3 tools/audit_citations.py --root .` runs clean and prints the tally
- [x] Claim extractor validated against known-good citations
- [x] Re-ran after tightening the extractor: DRIFT 1512 → 48, which is the
      false-positive rate measured rather than assumed

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
