# CHG-1897-retire-research-corpus

## The unindexed corpus that contradicted the indexed one

| Field | Value |
|-------|-------|
| Created | 2026-09-28 |
| Last updated | 2026-09-28 |
| Owner | build agent |

## Context

`research/` held 18 tracked files, 160 KB, that appeared in **no index** and
were covered by **no gate** — while seven Obsidian wikilinks pointed *into* it.
It was simultaneously invisible to the documentation map and load-bearing for
the vault.

Two files shared a filename with a `docs/` document marked `status: done`, and
the drafts were **longer**, so search and grep surfaced the wrong file first:

| Fact | `research/jev-integration.md` (draft, 509 lines) | `docs/jev-integration.md` (done, 444 lines) |
|---|---|---|
| JEV cost | `$0.042/MTok input` | `$0.00002/call` |
| Latency | `70ms-500ms` | `70ms` |

A 2000x disagreement, on the one number that governs whether a call is worth
making. `AGENTS.md` repeats the `docs/` figure, so the repository contradicted
itself with nothing red anywhere.

## Approach

Move the files out of the repository rather than delete them — agreed with the
owner. The work survives, and stops being greppable from a checkout, which was
the actual defect: a wrong fact that an agent can find is worse than no file.

Destination: `~/projects/psp-latro-research-archive`.

## Tasks

- [x] Copy the 18 files outside the repository, verify the count, then `git rm -r research/`
- [x] Repoint the seven wikilinks to canonical targets
- [x] Drop the two links with no canonical equivalent rather than point them at a wrong target
- [x] Repoint `scripts/jev-parity-check.py`'s citation (see Notes)
- [x] Verify every new wikilink target by hand
- [x] Confirm no `research/` path reference survives in any tracked file

## Verification

- [x] `python3 scripts/check-doc-index.py` — exit 0, 125 documents
- [x] `check-conflict-markers.sh` — pass
- [x] `python3 scripts/doc-status.py --check` — pass
- [x] `bash scripts/check-context.sh` — pass
- [x] Seven wikilink targets confirmed to exist on disk
- [x] Archive confirmed: 18 files at `~/projects/psp-latro-research-archive`
- [ ] `make pre-merge-check` — not run; the diff is `docs/` plus one docstring in
      `scripts/jev-parity-check.py`, with no C touched. Run before merge.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

**Two things were found on the way that the move did not cause.**

`docs/jev-integration.md:441` linked to `[[research/jev-integration|JEV
Integration Guide]]` — **itself**, via the draft that contradicts it. A document
pointing at its own negation is the sharpest form this defect took.

`scripts/jev-parity-check.py:22` cited `research/balatro-ui-reference.md §4` for
its parity rules. **That pointer was already wrong before this change** — the
draft's §4 is "Animation Behaviour", not parity rules. Repointed to
`docs/jev-integration.md` §5, where those rules actually live. The rules
themselves were already stated inline in the docstring, so only the provenance
was wrong.

**The wikilinks were verified by hand, and that is the part worth remembering.**
`check-doc-index.py` validates markdown links and backticked repo paths, but not
`[[wikilinks]]`. All seven could have broken under a green gate. This is the
same shape as the table defect (#1882) and as the unindexed corpus itself: a
class of defect with no gate at all. Recorded as a candidate gate in the
repo-health plan (#1895).

**Deliberately dropped:** `research/balatro-algorithms` and
`research/psp-hardware-specs`. Neither has a canonical equivalent, and pointing
a vault link at a merely-adjacent document is the same error in a smaller size.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
