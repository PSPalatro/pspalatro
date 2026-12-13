---
type: change
status: archived
area: build
tags: [chg, bump,build,number]
created: |
---

# CHG-1369-bump-build-number

| Field | Value |
|-------|-------|
| Created | 2026-09-12 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

main moved `61ac8beb` → `2d99455e` (two merges, four commits: #1367 and #1368) and `VERSION` stayed at 2456. `make version` on the post-merge tree therefore reads `Build number 2456`, `Build string v2456_2d99455e`, `EBOOT title PSPalatro v2456` — the same number the pre-merge build carries, so a build from either tree presents identically on the splash and menu. That is exactly the property the build-number scheme exists to provide, and it decays on every merge that does not end with a bump. `make bump` is manual by design, so the number moves only when someone remembers, and nothing goes red when they don't (#1369).

## Approach

- `VERSION` 2456 → 2457, the scheme's documented `PREV+1` increment.
- Nothing else moves. `git grep -nE '\b2455\b|\b2456\b' -- . ':!docs/changes'` finds no hits, so no script, test, or test-data file pins the old number; and `tests/integration/golden/golden.json`'s `game_build` is provenance only, and the visual gate is a per-pixel tolerance compare whose `sha256` is a provenance self-check on the committed `.raw` rather than a capture comparison — so the five screen goldens are unaffected by the number moving (measured on build 2496: CHG-1402).
- The packed title follows the file: `PSP_EBOOT_TITLE = PSPalatro $(VERSION_TAG)`, and `VERSION_TAG` derives from `VERSION_BASE := $(shell cat VERSION)`.
- Deliberately out of scope: the durable mechanism. Whether the number moves through a merge-gate check, a land-time job on main, or a display tag derived from the commit count was #1369's open question — **answered by CHG-1401**, which derived the number from `git rev-list --count HEAD` and retired both `VERSION` and `make bump`.

## Tasks

- [x] `VERSION` 2456 → 2457
- [x] confirm nothing outside the records pins the old number, and the goldens are unaffected
- [x] confirm the EBOOT title is derived from `VERSION`
- [x] `make version` reports 2457 on the branch
- [x] change record + INDEX row

## Verification

- `make version` on this branch: `Build number 2457`, `Display tag v2457`, `Build string v2457_2d99455e`, `EBOOT title PSPalatro v2457`.
- `git grep -nE '\b2455\b|\b2456\b' -- . ':!docs/changes'` → no hits.
- `bash scripts/check-chg-record.sh` → exit 0.
- Not run: a full EBOOT build. The title path is verified at the Makefile level (`PSP_EBOOT_TITLE = PSPalatro $(VERSION_TAG)`, `VERSION_BASE := $(shell cat VERSION)`) rather than by reading `PARAM.SFO` back from a freshly packed EBOOT.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- **`make bump` reports success on a commit that was rejected.** The target chains `git commit … ; echo "✅ Version bumped: v$PREV → v$NEW (committed — push when ready)"`, so the success line prints whether or not the commit landed. In this branch it did not: the pre-commit AI-enabler hook (`.githooks/pre-commit`) rejected it, because a fresh worktree has none of the OpenLore artifacts it requires (`openlore analyze`, dependency graph, llm context, call graph, summary doc, codebase doc) — so every commit in a new worktree is blocked until the analysis is run. `VERSION` was written and left uncommitted while the target reported it committed. The hook's own documented bypass (`SKIP_AI_VERIFY=1`) was used here, this branch being file-only. **Historical as of 2026-09-13:** `.githooks/pre-commit` has since been reworked — it guards protected branches, enforces the change-record gate, and runs `make pre-merge-check` when a `.c`/`.h` is staged (skipped otherwise); it no longer requires OpenLore artifacts and has no `SKIP_AI_VERIFY` path.
- The alternative to a manual bump — a display tag derived from the commit count on main — is what the retired `git describe` shorthand already did, and it was rejected here as hash-buried. **That objection was aimed at `git describe`'s composite `v0.14.2-570-g6bd0c898`, which carries a hash, and it does not reach a bare count:** `git rev-list --count HEAD` prints `2496`, a plain integer a person reads — which is what CHG-1401 landed.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
