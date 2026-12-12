---
type: change
status: archived
area: project
tags: [chg, ubsan,findings,fail,the,run]
created: |
---

# CHG-1398-ubsan-findings-fail-the-run

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

`Unit Tests (Host)` went green with recoverable UBSan reports in its log — same badge, same
`All suites passed`, on two runs that differ only in whether a real defect class was
reported:

| run | base | job | `runtime error:` lines |
|---|---|---|---|
| `34704879179` | `12c49968` | success | 2 (the #1390 `index -1` findings) |
| `34750892233` | `f14227d6` | success | 0 |

A run that found nothing and a run that found two real defects were indistinguishable
without opening the step log, so the class could accumulate on `main` with no red signal.

**Correction to the issue's mechanism sentence, verified against the tree.** The issue says
the `run` target sets `UBSAN_OPTIONS=halt_on_error=0`. That line was added by `0aa6c3c6`
(2026-09-08) and is **not** in the tree now — `git show github/main:tests/unit/Makefile |
grep -c halt_on_error` → 0, and `git log -S halt_on_error -- tests/unit/Makefile` shows only
the addition, so it went away inside a merge (which `-S` skips by default). The behaviour it
described is unchanged and is still the root cause: `halt_on_error` defaults to 0 and no
`-fno-sanitize-recover` is set, so UBSan's own default is to recover — proven below on the
Linux mirror, where the planted finding prints and the suite still exits 0.

## Approach

The `run` recipe now captures each suite's output (still printing it), scans it for
`runtime error:` once the loop is done, and fails the run when a finding is not covered by
an explicit waiver:

- **Every suite still runs**, so a run reports all findings rather than the first — the
  property the issue asked to preserve. Nothing sets `halt_on_error=1`, and
  `-fno-sanitize-recover` is not used for the same reason: stopping at the first finding
  would trade one blind spot for a narrower one.
- **Waivers by pattern, never by class**: `tests/unit/ubsan-waivers.txt`, one ERE per
  non-comment line, fed to `grep -vEf`. Empty — the committed state — means strict: no
  finding is tolerated. A waiver that stops matching does not weaken anything else.
- **Suite failures and findings are reported and fail separately**, and the findings block
  names the suite each line came from.
- **ASan needs none of this**: it aborts, which already fails the suite.
- **Darwin compiles without sanitizers** (the `ifeq ($(UNAME_S),Darwin)` branch), so the
  scan is a no-op locally — verified rather than assumed: 102 PASS, exit 0.
- Logs land in `build/unit-run-logs/<target>.log` (inside the gitignored `build/`), so a
  failing run leaves the raw output behind.

## Tasks

- [x] Capture each suite's output and scan it for `runtime error:`
- [x] Fail on unwaived findings while still running every suite
- [x] Waiver file, strict when empty
- [x] Prove it on Darwin (planted report) and on the Linux mirror (real UBSan + ASan)

## Verification

Darwin — no sanitizer, so the scan's code path is exercised with a planted report from a
suite that still exits 0:

| case | result |
|---|---|
| clean tree | exit 0, 102 PASS / 0 FAIL, `All suites passed` ✅ |
| planted `runtime error:` in a suite that exits 0 | **exit 2** with `↳ 1 unwaived runtime error(s) in test_example` and `❌ FAILED: 1 sanitizer finding(s) that no waiver covers` — while the suites themselves read **PASS=102 FAIL=0** ✅ |
| same, with an explicit waiver pattern | exit 0, `All suites passed` ✅ |
| restored | exit 0, working tree clean ✅ |

The middle row is the whole point: every suite passed and the run failed anyway — the case
that used to be a green CI job.

Linux mirror (`psp-ut-linux:24.04`, gcc 13.3, the runner's `-fsanitize=address,undefined`,
sources mounted read-only):

| run | tree | planted finding | suites | run exit | log |
|---|---|---|---|---|---|
| 1 | this branch, clean | no | 102 PASS / 0 FAIL | 0 | `All suites passed`, 0 findings |
| 2 | **base** (`0c23e99a`), planted | yes | 102 PASS / 0 FAIL | **0** | `test_example.c:16:9: runtime error: signed integer overflow: 2147483647 + 1 cannot be represented in type 'int'`, then `All suites passed` |
| 3 | this branch, planted | yes | 102 PASS / 0 FAIL | **2** | the same line, then `❌ FAILED: 1 sanitizer finding(s) that no waiver covers` and `FAILED: 1 unwaived sanitizer finding(s)` |

Rows 2 and 3 differ **only** by this change: the same tree contents (a `git archive` of the
commit), the same planted finding. Row 2 is the bug reproduced on the runner's own toolchain
— a real `runtime error:` line, every suite passing, exit 0, a green job — and it also
demonstrates the mechanism correction above: no `halt_on_error` setting was needed for UBSan
to print and continue. Row 3 is the same run with the scan in place: the suites still all
pass and the run fails, with the offending line quoted. The planted defect is a signed
integer overflow because UBSan reports it while ASan stays silent, leaving the suite's own
exit code at 0 — so the exit code can come from nothing but the scan.

Row 1 is the control that matters for landing: with the scan in place the real Linux suite
reports zero findings, so this change does not turn `main` red.

Run 2's log is the pre-change behaviour captured directly rather than inferred from the two
CI runs quoted at the top, and it is why the fix targets what a suite *printed* rather than
its exit status.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- **Why the scan is in the `run` target rather than the CI step.** `make test` (root),
  `make -C tests/unit run` and CI's `run: make -C tests/unit && make -C tests/unit run` all
  funnel through this one recipe, so the runner and every local invocation get the same
  verdict, and no workflow edit can drift from the Makefile.
- **The trade-off**: output is captured per suite and printed after it finishes instead of
  streaming, in exchange for a status that does not depend on `PIPESTATUS` (a bash-ism
  `/bin/sh` lacks on the runner) and for logs that survive a failing run. Each suite runs in
  well under a second here, and the alternative — `tee` plus `PIPESTATUS` — would have to be
  re-derived on any shell change.
- **The mirror's `-k` build reports exit 2 in all three runs**, on `test_draw_gameplay`: it
  needs `build/generated/tex_manifest.h`, which the *root* `make test` generates, while the
  mirror invokes `make -C tests/unit` directly (the tree's own error text names the two
  generated files). The identical failure appears in the base tree's build, so it is not
  attributable to this change, and the suite verdicts — 102 PASS / 0 FAIL — match across all
  three runs. Worth fixing in the mirror recipe, not here: it is a property of how the
  container invokes make.
- A waiver is deliberately awkward to write (one ERE per line, reason on its own comment
  line) so that tolerating a finding is a visible, reviewable act rather than a silenced
  class. When this was written the file had no active patterns.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
