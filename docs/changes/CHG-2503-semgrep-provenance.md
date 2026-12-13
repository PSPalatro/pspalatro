---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2503-semgrep-provenance

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-20 |
| Last updated | 2026-10-20 |
| Owner | build agent |

## Context

`make pre-merge-check`'s fast lane has been unpassable on `main`: `semgrep-check`
reported two `no-unprovenanced-anim-constant` errors at `src/screen/endgame.c:42-43`.
The rule (`semgrep-rules/no-unprovenanced-anim-constant.yml`) matches any
`#define … <digit>` under `src/screen/*.c` without `// REF` on the same line; both
endgame wash constants carry a provenance comment, but not in the recognised form.

The cost was not the two findings. It was that every commit in the session used
`PSP_LATRO_SKIP_FAST=1`, so the whole fast lane — conflict markers, CHG record, doc
index, clang-format — was bypassed at commit time. A gate nobody can pass is a gate
nobody reads, and one branch reached a push carrying unresolved conflict markers as a
result.

## Approach

Annotate the two constants with the `REF:` the rule asks for, naming `CHG-2453`,
which already records the measured wash. Values and pixels are unchanged; the change is
a comment on two lines.

The alternative — loosening the rule to accept any trailing comment — was rejected. The
rule's point is that a constant carries a *declared source*, and `REF:` is that
declaration; widening the pattern would let an arbitrary comment pass as provenance.

## Tasks

- [x] Add `// REF: CHG-2453 …` to `ENDGAME_OVERLAY_WIN` and `ENDGAME_OVERLAY_LOSS`
- [x] Confirm `semgrep-check` is green on the branch and was red on `main` at `6d275ee6`

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [ ] Visual verification (if UI change)

## Context sync



- [x] No — change is internal, no context update needed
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
