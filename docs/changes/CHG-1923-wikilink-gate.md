# CHG-1923-wikilink-gate
type: doc
status: done
area: project
tags: [template]
---

# CHG-1923-wikilink-gate

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-28 |
| Last updated | 2026-09-28 |
| Owner | build agent |

## Context

`check-doc-index.py` rule 6 reads markdown links — `[text](path)`. This corpus is
actually written in Obsidian wikilinks: `[[docs/README]]`, **937 of them**. Rule 6
cannot see one, so a wikilink was invisible to the corpus gate.

The gap is not hypothetical. When `research/` was retired (#1897) seven links had
to be repointed from the markdown form to the wikilink form, and every one was
verified **by hand** because no check could do it. A rename of any of those
targets would now pass a green gate.

## Approach

Measure the corpus first, then write the rule against Obsidian's actual
resolution rather than against the obvious reading.

**Measured before the rule existed.** Resolving all 937 under vault-root rules,
**5 did not resolve.** Three were false positives of a naive reader:

- two are backticked house-style prose — `` `[[wikilinks]]` ``, which Obsidian
  renders literally. `docs/project/quality.md` states that rule in those words.
- one is a quoted link inside a dated change record.

One is a genuine break: `docs/changes/CHG-1858-eboot-icon-assets-path.md` links
to `CHG-1855-seed-before-render-test-presets.md`, which was renamed to
`CHG-1855-ingame-golden-seed.md`. It sits in a dated corpus and is exempt, by the
same rule the link and table rules use — a dated record named a document that
existed when it was written, and correcting history is not what a dated corpus is
for. It is left broken **deliberately**, and that is the rule working.

**Three resolution behaviours, all of which the obvious reading gets wrong:**

| Written as | Read by a naive checker | Read by Obsidian |
|---|---|---|
| `[[docs/target]]` from `docs/ASSETS.md` | relative → fails | **vault root** → resolves |
| `[[docs/target.md]]` | fine | suffix optional → fine |
| `[[target]]` | fails | **basename**, anywhere → resolves |

Getting any of these wrong reports the corpus broken instead of finding the one
real defect, and a gate that cries wolf gets switched off. Each has a selftest
case.

## Tasks

- [x] Measure all 937 wikilinks before writing the rule
- [x] Add `check_wikilinks` — vault-root, optional suffix, basename fallback
- [x] Filter code spans first, so backticked `[[…]]` is not a link
- [x] Exempt the dated corpora, as rules 6 and 7 do
- [x] Add selftest cases 30–33
- [x] Control: prove it bites on a live document
- [x] Document rule 8 in the checker header

## Verification

- [x] `make -C tests/unit check-doc-index-selftest` — 33 cases, each rule bites
- [x] `python3 scripts/check-doc-index.py` — clean corpus green, **0 false
      positives across 937 wikilinks**
- [x] Control — a `[[docs/does-not-exist-probe]]` appended to `docs/design/glossary.md`
      fails with the file:line and the target named
- [x] `bash scripts/pre-commit-checks.sh` — fast lane green
- [ ] `make test`
- [ ] `make pre-merge-check`

## Context sync

- [x] Yes — updated:
  - [x] `scripts/check-doc-index.py` header: rule 8 added to the rule list
  - [ ] `docs/project/CONTEXT.md` (no key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (no skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (no build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (no layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

**The control run is the part that makes the green number mean something.** A
rule that reports nothing on 937 links is either clean or not wired. Appending a
deliberately broken link to a live document and watching it fail is what
distinguishes those, and the answer was a hard failure naming `glossary.md:179`.

**One test failure was mine, not the rule's.** Case 31 expected exit 0 and got 1.
The rule was correct: the fixture's `docs/README.md` did not index the new
`target.md`, so the case was being judged on an *unindexed document* (rule 1) and
the wikilink verdict was never being read. A passing case here would have been a
pass for the wrong reason. Each of the five resolution forms was then confirmed
individually before the case was re-run.

**Case 33 is the exemption, and it is a decision worth naming.** The one real
broken link in the corpus is not fixed, because it is in `docs/changes/`. If a
reviewer wants dated records held to the same standard, that is a defensible
change — but it is a change to the exemption the link and table rules already
make, not a special case for one file.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
