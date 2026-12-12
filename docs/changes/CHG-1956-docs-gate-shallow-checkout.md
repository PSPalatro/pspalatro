---
type: change
status: done
area: ci
tags: [chg, ci, gates, doc-status]
created: |
---

# CHG-1956-docs-gate-shallow-checkout

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

#1956 reported that `doc-status --check` fails in CI on every documentation PR
with `docs/STATUS.md stamps sha 47dbb637, which is not a commit in this
repository`, while passing locally. It attributed the cause to the environment
and asked for the failing sha's provenance to be established before choosing a
fix.

The provenance is real and not pre-squash: `47dbb637` is the merge commit for
PR #1665 (2026-09-19), `git merge-base --is-ancestor 47dbb637 github/main`
succeeds, and its commit count is 2875, matching the recorded build. So the
"re-stamp before push" route the issue preferred was never needed, and neither
was relaxing the check.

The actual cause was in the workflow, not the document. `.github/workflows/ci.yml`
sets `fetch-depth: 0` on the `lint` job only. The `docs-gate` job — the one that
runs `pre-commit-checks.sh`, and therefore `doc-status --check` — used a bare
`actions/checkout@v4`, whose default is `fetch-depth: 1`. A depth-1 clone cannot
resolve a commit from twelve days earlier, so the check was reading a genuine,
present-in-`main` sha as absent. The issue's own evidence said "`.github/workflows/*.yml`
sets `fetch-depth: 0`", which was true of the file and false of the job.

A second, independent defect surfaced from the same CI log and had been hiding
behind the first. `check-context` also failed there, on `src/screen/` and
`src/ui/`. It extracts doc references with `grep -rhoP`, and BSD grep has no
`-P`: on macOS the extraction errored, `EXTRACTED` was empty, and the loop
iterated zero times, so the check printed "All src/ file paths resolve" having
checked nothing. Ubuntu has GNU grep, so the same script did extract — and then
rejected two real directory references, because the existence test was `-f`
(file) against paths written with a trailing slash. So the local pass and the CI
failure were the same script disagreeing with itself across two greps.

## Approach

Two changes, one per defect, plus a fail-closed guard.

1. `ci.yml`: `fetch-depth: 0` on the `docs-gate` checkout, with the reason
   recorded inline. The strictness of `doc-status --check` is unchanged; the
   runner simply gets the history the check needs.

2. `check-context.sh`: extract with a **plain** ERE and test existence with `-e`
   rather than `-f`, so a doc naming a directory resolves. The message still
   says "File not found" for a path that is absent entirely, which is the case
   that matters.

   Plain, specifically: the first attempt was `grep -rhoE '\`?src/...'`, keeping
   the optional leading backtick from the original PCRE. That still matched
   nothing on Ubuntu, because in POSIX ERE `\?` is a *literal question mark*
   (the quantifier is a bare `?`, and `\?` is BRE's escape) — GNU grep even says
   so: `warning: ? at start of expression`, exit 1, no output. BSD grep read the
   same bytes as a quantifier, so macOS passed and the runner matched nothing.
   Dropping the backtick entirely is not a cosmetic change: `src/` is the anchor,
   the backtick was decoration, and the `sed` downstream stripped it anyway. The
   pattern now contains no construct whose meaning differs between the two greps.
   Verified with GNU grep 3.12 installed locally, not by reasoning about POSIX.

3. `check-context.sh`: an empty extraction is now a FATAL failure, not a pass.
   This is the #1299 failure mode — a guard that cannot see its subject must not
   report success — and without it the next flag removal reintroduces the exact
   silent pass that hid this.

Deliberately not done: re-stamping `docs/STATUS.md`, and any tolerance for an
unresolvable sha. The stamp is correct, and tolerating unknown shas would let a
genuinely stale stamp through on any runner that cannot see history, which is
the failure the check exists to catch.

## Tasks

- [x] Establish the stamped sha's provenance (real, on main, not pre-squash)
- [x] `fetch-depth: 0` on the docs-gate job
- [x] Portable extraction in check-context.sh, and `-e` instead of `-f`
- [x] Fail closed on an empty extraction
- [x] Negative control: a fabricated sha must still fail the check
- [x] Change record and INDEX row

## Verification

- `make pre-merge-check` → exit 0 (clean unity build, host suite, cppcheck,
  memory budget, texture drift, DISC_ID isolation), re-run after merging main.
- **CI on the first push of this branch (run 1414)** — the real test, and it
  split the two defects apart exactly as diagnosed:
  - `doc-status --check` → **PASS** (was `stamps sha 47dbb637, which is not a
    commit in this repository`) — `fetch-depth: 0` confirmed on the runner.
  - `check-chg-record` → **PASS** (was `no mainline base ref`).
  - `check-context` → still failed, now on the new FATAL with an empty
    extraction, which is what exposed the `\?` mistake described above.
  So the depth-1 diagnosis was right and the `-E` repair was wrong. Both the
  fetch-depth fix and the fail-closed guard did their jobs: the guard turned a
  silent pass into a loud, diagnosable failure on the one machine that could
  see it.
- `check-context.sh` under **GNU grep 3.12** (installed locally for this) and
  BSD grep 2.6: byte-identical output on the real tree, both exit 0. The old
  pattern under GNU grep: `warning: ? at start of expression`, exit 1, no
  matches — the regression reproduced directly rather than inferred.
- Under GNU grep, all three directions: clean tree → 0; fixture with one bogus
  reference (`src/nope.c`) → 1, names the path; fixture with no `src/` mentions
  → 1, one FATAL line and **no** "All src/ file paths resolve" line.
- A doc naming the directory `src/ui/` resolves under both greps (the case that
  was failing in CI).
- `python3 scripts/doc-status.py --check` → exit 0 on the real stamp.
- Negative control: the stamp rewritten to the fabricated sha `deadbee` → exit
  1, "which is not a commit in this repository". The gate still bites; the fix
  did not make every sha pass.
- `check_doc_index.py` 125 docs ok; `check-chg-record.sh` ok; `check_ci_local_parity.sh` ok;
  `ci.yml` parses and both jobs carry `fetch-depth: 0`.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [x] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

The generalisable lesson is already in the codebase as #1299 and is worth
restating because this gate broke the same way: a check that reports success
without having examined its subject is worse than no check, because it is
counted as evidence. `grep -P` on macOS turned `check-context` into a
permanently-green local gate whose only real exercise happened on a runner a
few hundred miles away. The empty-extraction guard is what stops the next
version of the same mistake from being silent.

That guard earned its place immediately, and in the most useful way available.
The `-E` repair in the first commit was wrong (`\?` is literal in ERE), so CI
went red on the FATAL instead of green on another silent pass — and named the
cause in one line. Had the guard not been there, that same mistake would have
shipped as "locally green" and been found by the next person to move a file.

The transferable habit: **prove the portability claim on the other platform
rather than reasoning about it.** macOS has BSD grep and CI has GNU grep, and
the two disagreed about a single byte in a regex. Guessing from POSIX was not
enough — I had to install GNU grep 3.12 locally to see
`warning: ? at start of expression` and confirm the new pattern matches. A
container was unavailable (docker and colima both stopped), and a Python
simulation was worse than useless because Python's `re` reads `\?` the BSD way
and so could not distinguish the two cases at all.

Worth noting for whoever reads the next red CI badge: the belief that Actions
is refused account-wide (recorded in my notes and in #1532) is stale. Recent
runs execute and have logs; this one was a genuine gate defect.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
