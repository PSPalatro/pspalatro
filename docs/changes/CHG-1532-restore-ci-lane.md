# CHG-1532-restore-ci-lane

## CI restored, and confirmed inert

| Field | Value |
|-------|-------|
| Created | 2026-09-28 |
| Last updated | 2026-09-28 |
| Owner | build agent |

## Context

`e26c5705` ("disable CI/CD") removed `.github/workflows/ci.yml`, and since then
**every gate in this repository has run only when a human remembered, on that
human's machine**. That is why six mangled table rows survived a green gate
while landing #1871, and why that push needed `PSP_LATRO_SKIP_PRE_PUSH=1`.

Removing the file also left a check passing vacuously. `check_ci_local_parity.sh`
reads `ci.yml` and reports *"no workflow at … — nothing for CI to build, parity
vacuous"* when it is absent, so the guard that exists to catch *"a surface only
CI can build is a surface no local run can fail on"* had nothing to guard.

## Approach

Restore a deliberately narrow workflow, and record what actually happens when it
runs.

**Narrower than the original on purpose.** The deleted file was 355 lines and
7 jobs. Restored: `lint` (verbatim) and `docs-gate`. **Not** restored: `psp-build`,
`psp-boot`, `asset-validation`, `merge-gate` — they need the SDK or minutes of
runner, and `make pre-merge-check` covers the same ground locally.

`lint` is carried over **verbatim**, not rewritten. `check_hook_fast_lane.sh`
asserts its exact shape (pinned `CLANG_FORMAT_VERSION`, `rc=$?` exit-code
capture, `PATHS=(src/ tests/ …)`, printing the diff), and `pre-commit-checks.sh`
reads its version pin as the local pin. Improvising a replacement satisfied
neither, and the comments in that job record #1397 and #1448 — a red badge with
no diagnostic, and main's newer lines failing a file the author never touched.

## Tasks

- [x] Write a `pull_request`-only, seconds-scale workflow
- [x] Discover the `lint` contract by failing `check-hook-fast-lane`
- [x] Recover the original job from `e26c5705^` and restore it verbatim
- [x] Re-add the conflict-marker step
- [x] Add the `docs-gate` job (corpus, 29-case self-test, fast lane)
- [x] Fire it on a real PR and record the result
- [x] Record the measurement in `docs/STATUS.md`

## Verification

- [x] `make -C tests/unit check-hook-fast-lane` — OK, 7 checks pinned
- [x] `check_ci_local_parity.sh` — OK, no longer vacuous
- [x] `python3 scripts/check-doc-index.py` — exit 0
- [x] `make -C tests/unit check-doc-index-selftest` — 29 cases
- [x] `bash scripts/pre-commit-checks.sh` — green, and exits 1 on a bad tree
- [x] `make pre-merge-check` — see Notes
- [ ] The workflow itself has never executed a step, and cannot here

## Context sync

- [x] Yes — `docs/STATUS.md`'s standing operational fact now carries the
      measurement rather than the assumption

## Notes

**Task 5 of the repo-health plan has its answer, and it is a negative result.**
The workflow fired on this branch's own PR: the job was scheduled, ran for
**3 seconds, and produced no log at all** — it never reached a step.

| Check | Result |
|---|---|
| Runs recorded | 100 |
| Runs passed | **0** |
| This run | `failure`, 3 s, `log not found` |
| `actions/permissions` | `enabled=true`, `allowed=all` |
| `users/…/settings/billing/actions` | **404** |

The 3-second no-log failure is the signature the standing ruling already
describes — *"a job that fails with zero steps was never run and is not a verdict
either way"*. Actions being enabled rules out a configuration fault; the billing
404 locates the block at the account. `docs/STATUS.md` now says so with the
numbers, so nobody re-derives it.

**The workflow file still earns its place while inert.** It re-arms
`check_ci_local_parity.sh`, and it is the reference the local pin is read from.

**The first attempt failed `make test` and the test was right.** A three-step
workflow with no `lint` job broke a contract nobody had to invent — the assertion
already existed and was waiting. Finding it required running the full lane, not
the docs gate this change is about.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
