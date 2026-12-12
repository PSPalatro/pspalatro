---
type: change
status: active
area: dev
tags: [chg, ci, guard, red-mainline]
created: |
---

# CHG-1697-ci-guard-after-disable

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

`make test` exits 2 on **every** branch at two `run:` prerequisites:

- `check-hook-fast-lane`: `tests/unit/check_hook_fast_lane.sh` reads the lint
  job and a markers line out of `.github/workflows/ci.yml`
- `check-ci-parity`: `tests/unit/check_ci_local_parity.sh` FATAls when the
  workflow is absent

`e26c5705` ("chore: disable CI/CD, remove GitHub Actions workflow") deleted the
whole `.github/workflows/` directory deliberately — CI is refused account-wide
(#1532). Both guards kept auditing the file and failed closed on its absence,
so every lane's gate failed at a step no lane touched, and the broken
pre-push prerequisite pushed sessions onto `PSP_LATRO_SKIP_PRE_PUSH=1`.

Reproduced on a detached worktree at `github/main` (`6391ca57`): both targets
fail with the exact lines in #1697. The test files were not touched since the
disable commit (`git log e26c5705..github/main -- <both scripts>` is empty
apart from this fix), so the shipping decision regressed under pinned guards —
the guards are what needed updating, not the disable.

## Approach

The disable stays. The guards now treat an absent workflow as "nothing to
audit" instead of failure:

- `check_hook_fast_lane.sh`: the CI markers-line check and the whole Code
  Style section 5 run only `if [ -f ci.yml ]`. The committed-markers invariant
  is still pinned twice locally — the pre-merge gate `--head` check and the
  pre-push lane `--head` check, both asserted unconditionally in the same file.
- `check_ci_local_parity.sh`: a missing workflow means CI defines no build
  surfaces, so parity holds vacuously — note plus `exit 0` instead of FATAL.

Not changed: `pre-commit-checks.sh` and `check_golden_json_style.sh` already
degrade gracefully on a missing pin (`[ -n "$CI_PIN" ]` / NOTE branch), and
`semgrep-check.sh` only mentions the workflow in a comment. Same class
checked, only the two failing members touched.

## Tasks

- [x] Gate the CI-text assertions in `check_hook_fast_lane.sh` on the file existing
- [x] Vacuous-pass in `check_ci_local_parity.sh` when the workflow is absent
- [x] Teeth: fake-workflow controls fail as before (see Verification)
- [x] Change record, `check-chg-record.sh`, `pre-commit-checks.sh`
- [x] `make -C tests/unit check-hook-fast-lane check-ci-parity` green

## Verification

- [x] `bash -n` on both scripts — syntax OK
- [x] `make -C tests/unit check-hook-fast-lane` → OK line, 7 checks pinned
- [x] `make -C tests/unit check-ci-parity` → vacuous-pass note, exit 0
- [x] Teeth, fake root with a regressed workflow: hook guard reports 6 ERRORs
      (missing markers line, exit-code capture, diff print, tests/ pathspec,
      version pin, pinned install) — the assertions still fire while a workflow
      exists. Parity guard reports `MISS ci.yml:4 nosuchdir_xyz123` and FAILs.
- [x] `bash scripts/check-chg-record.sh`, `bash scripts/pre-commit-checks.sh`
- [x] `make test` — see Run log below

## Run log

`make -C tests/unit check-hook-fast-lane check-ci-parity` → both exit 0.
`bash scripts/check-chg-record.sh` → change record ok (1 record, 1 row).
`python3 scripts/check-doc-index.py` → 132 problems on clean main, 132 with
this change (0 new; the corpus check is independently red on main — outside
this issue, commit and push lanes used their documented escapes for that
pre-existing failure only).

## Context sync

- [x] No — internal dev-gate change, no context update needed

## Notes

**Not verified / not changed.** Whether CI should come back is #1532's call,
not this record's — if a workflow reappears, sections 3 and 5 resume auditing
it with zero changes. The `1698`/`1699` duplicate pair (same title, follow-up
of in-flight #1624) is left for its owner; not touched here.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
