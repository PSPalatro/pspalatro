---
type: change
status: archived
area: project
tags: [chg, golden,json,style]
created: |
---

# CHG-1440-golden-json-style

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

`make golden-update` ends every capture with a style-dirty tree. The harness writes
`tests/integration/golden/golden.json` with python's own `json.dump(..., indent=2)`
serialisation, but the fixture lives under `tests/`, which is inside the repo's style
pathspec (`git clang-format --diff -- src/ tests/ ':!src/generated'`), and clang-format
formats a JSON document as one whole file. So the first `git clang-format` after a capture
rewrites it, and whoever regenerated a golden had to know to reformat by hand before
committing. The failure mode is invisible locally and surfaces later as an unexplained
diff in someone else's branch.

Changing the writer to `indent=4` does not fix it, and that is measurable: python emits
3,738 B for this document where clang-format emits 3,932 B. Indentation width is only one
of the choices involved — clang-format also breaks the long `capture_mechanism` and
`ppsspp_backend` string values onto their own line, which no `json.dump` call produces.
Imitating the formatter's output is the wrong shape of change anyway: it would have to
track clang-format's own heuristics (`IndentWidth: 4`, `ColumnLimit: 120`, ...) forever.

## Approach

Run the formatter over the file, where the file is written. `ppsspp_headless_smoke.sh` now
runs `clang-format -i` on `golden.json` immediately after the sync heredoc that writes it:

- `$CLANG_FORMAT` if set, else `clang-format` on PATH. A missing formatter prints a NOTE
  naming the one-line fix and leaves the writer's style in place, rather than failing a
  capture whose frames were already written.
- The call sits inside an `if !`, so under the script's `set -euo pipefail` a formatter
  error warns instead of aborting the run after the JSON was successfully synced.
- `clang-format -i` is idempotent, so a fixture that did not change stays byte-untouched —
  the harness's existing "no provenance churn when the frame did not change" property is
  preserved.
- No style flag is needed: the fixture is formatted at its real in-repo path, so
  clang-format discovers the repo's own `.clang-format`.

Alternatives considered:

- **Exclude the fixture from the style pathspec** (`':!tests/integration/golden'`, mirroring
  the `src/generated` exclusion). Rejected: it introduces a second style regime for a single
  file, and with the writer's style governing, the next capture would reflow the whole
  document — a large, meaningless diff in a file whose diffs are read as provenance.
- **Emit `indent=4` from the writer.** Rejected on measurement, above.
- **Format in the `golden-update` Makefile target rather than in the harness.** Rejected:
  the harness is also run directly (`make golden-test` and CI-adjacent callers), and a
  normalisation that lives only in the target leaves that path dirty — the same class of
  gap as the bug itself.

## Tasks

- [x] Format `golden.json` in the update path (`tests/integration/ppsspp_headless_smoke.sh`)
- [x] `tests/unit/check_golden_json_style.sh` pinning both halves of the contract
- [x] Wire it into `tests/unit/Makefile` (`check-golden-json-style`, included in `run`)
- [x] Document the step in `tests/integration/golden/README.md`

## Verification

- [x] `bash tests/unit/check_golden_json_style.sh` → 3 PASS under the CI pin (22.1.8): the
      committed fixture is clang-format clean; the writer's own serialisation formats back to
      the committed bytes (3,932 B); the formatter call sits after the write (line 394 > 379)
- [x] CI on the first pushed head → Code Style and Unit Tests **failed**, and both failures
      were real: the styles job was diffing a stale base (`main` had moved to `e96d8209`, the
      sibling #1445 merge, whose own last commit `f3abeeea` is titled "CI Code Style"), and
      the unit job failed check 1 because it installs no clang-format of its own — the runner
      binary is not the pin the Code Style job uses. Rebased onto `e96d8209`; only
      `docs/changes/INDEX.md` conflicted, resolved by keeping both rows
- [x] Both branches of the version gate exercised: pinned 22.1.8 → the strict check runs and
      passes; a shim reporting 19.1.0 (the runner condition) → NOTE + skip, still exit 0
- [x] Re-ran after the rebase: `make -C tests/unit` (incl. `check-ci-parity`,
      `check-chg-record-merge`, `check-main-c-protection`), `check-chg-record.sh`,
      `check-context.sh` → green
- [x] `git clang-format --diff --staged -- src/ tests/ ':!src/generated'` → clean
- [x] `bash scripts/check-chg-record.sh` → ok, 1 record / 1 row
- [x] `bash scripts/check-context.sh` → passed
- [x] `make test` → `All suites passed` (exit 0; `check-test-targets` reports 76 suites)
- [x] `PSP_LATRO_SKIP_CPPCHECK=1 bash scripts/pre-merge-check.sh` → `GATE_EXIT=0` (76 PASS /
      0 FAIL, clean build included; memory budget 13,409 KB free against 11,776 KB)
- [x] Build passes (`make clean && make`) — not applicable, no PSP source touched
- [ ] Visual verification — not applicable: no rendered output changes; the fixture's
      content is unchanged, only the whitespace around it

## Context sync

- [x] Yes — updated:
  - [x] `tests/integration/golden/README.md` — the golden workflow's home, so the format
        step is recorded there rather than restated in `docs/project/WORKFLOWS.md`
  - [ ] `docs/project/CONTEXT.md`
  - [ ] `docs/project/REFERENCES.md`
  - [ ] `docs/project/WORKFLOWS.md`
  - [ ] `docs/ARCHITECTURE.md`
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- One careful detail on the test side: clang-format discovers `.clang-format` from the
  **file's** path, so a scratch copy under `<local>/tmp` silently gets LLVM defaults (2-space
  indent) while the in-repo fixture gets the repo's style. The test therefore passes
  `--style=file:<repo>/.clang-format` for its out-of-tree copy. An earlier measurement in
  this lane quoted 3,895 B / 3,733 B from exactly that mistake; the in-repo pair above
  supersedes those figures.
- The third assertion pins the call site, so reverting the fix fails in this test rather
  than reappearing as unexplained churn.
- Check 1 is deliberately version-gated: it reads CI's `CLANG_FORMAT_VERSION` pin from
  `.github/workflows/ci.yml` and enforces "the fixture is style-clean" only under that exact
  version, reporting NOTE + skip otherwise. CI's Unit Tests job installs no clang-format, so
  an unpinned runner binary would otherwise fail the suite over a property it is not the
  authority on — and that job's exit code is what blocks the merge, so a warning would not do.
- `scripts/pre-commit-checks.sh` already warns about local-versus-pin drift; the gate above
  is not a second warning of that kind, it is the same stance applied to a check whose
  failure would otherwise be an unexplainable red build.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
