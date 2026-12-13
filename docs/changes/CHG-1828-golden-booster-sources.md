# CHG-1828-golden-booster-sources
type: doc
status: done
area: project
tags: [tests,golden,fixtures]
---

| Field | Value |
|-------|-------|
| Created | 2026-09-26 |
| Last updated | 2026-09-26 |
| Owner | build agent |

## Context

`check-golden-fixtures` failed on `booster`:

```
FAIL booster: the record declares no `sources`, so the commits since its anchor
cannot be attributed to the code that draws it and nothing would ever report it
going stale (#1600)
```

It is a hard step 0 of `make pre-merge-check` and a prerequisite of the unit
test target, so `make -C tests/unit test` aborted before the test loop started.

The real cost was not a red line. `booster` was the only one of **eleven** screen
entries in `golden.json` without a `sources` list — every sibling (`menu`,
`shop`, `ingame`, `cashout`, …) has one. From
`tests/unit/check_golden_fixtures.py:292-303`, `sources` is the watch-list that
makes staleness *reportable*: without it, commits touching the code that draws a
screen can never be attributed, and nothing would ever flag that screen's golden
going stale.

## Approach

Declare the two files that actually draw the booster panel:

```json
"sources": [
    "src/screen/booster.c",
    "src/screen/shop.c"
]
```

`booster.c` builds the panel (`ui_build_booster_open` /
`ui_update_booster_open`); `shop.c` draws it over the shop screen. Both paths
must exist in the tree — the checker rejects a source that names nothing,
because the drift report would then print a false verdict instead of a gap
(#1600).

## Tasks

- [x] Declare `sources` for `booster` in `golden.json`
- [x] `check-golden-fixtures` exits 0
- [x] Unit suite runs to completion again

## Verification

- [x] `make -C tests/unit check-golden-fixtures` → exit 0, `booster: 2 declared source(s)`
- [x] Anchor check resolves: `booster 34 commits behind v0.14.2-1303-gf8f93c59`
- [x] `make -C tests/unit test` → `=== 42 tests: 42 passed, 0 failed ===`
- [x] `make -j1 check-dev-build` → `GATE_EXIT=0`
- [ ] `make -j1 pre-merge-check` → exits 2 on `make test`, from #1827 only (see Notes)

The suite reaching completion is itself the verification. Nothing about a
fixture-metadata entry can fail a test; what proves the fix is that tests now
run at all — and the first thing they found was a three-day-old contradiction.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

**What the unblocking exposed, left open deliberately.** `test_sidebar` now runs
and fails:

```
Assertion failed: (chip->x == 90.0f && chip->y == 84.0f),
function test_sidebar_score_row_glyph_is_the_stake_chip
```

That is **#1827**, still pre-existing: `github/main` has the test asserting x=90
while `src/ui/sidebar.c` sets 88, since `fe688569` (#1775). This change touches
only `golden.json` and neither of those files. Deciding whether 88 or 90 is
correct is a #1775 question about the score value box geometry, not a
fixture-metadata one, so it stays a separate issue — bundling it would have
hidden both the author and the invariant.

This is the whole point of the fix: the failing fixture check was masking the
entire unit suite, which is how that contradiction survived three days.

**A JSON-rewriting mistake worth recording.** The first attempt set `sources` via
`json.load` + `json.dump(indent=4)`. That reflowed 24 lines of unrelated entries
and escaped a Unicode em-dash to `\u2014`. Reverted and redone as a targeted
`patch` on the four lines that actually needed to change. Worth stating because
`check-golden-fixtures` passed *either* way — the corruption was invisible to the
check and would have landed in a commit as unrelated churn. When editing a
checked-in JSON record, edit it as text.

**All eleven screens now report `PRESUMED STALE`** (34+ commits behind their
anchors; `runinfo` is 327). That is informational, not a gate failure, and
predates this change. Re-recording is `make golden-update` per screen and needs
a deployed runtime. The anchor check doing its job on all eleven is the intended
behaviour, not a new problem.

**Per-screen frame indices remain a limitation.** #1831's render-test slot 12
warps to the shop with a Booster in stock and deliberately lands *before* the
purchase, so it cannot be captured as a settled frame under the single global
`frame_index` (120) contract. Motion screens need a per-screen frame index
before they can carry goldens at all.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
