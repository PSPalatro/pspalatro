---
type: change
status: archived
area: build
tags: [chg, ci,artifact,quota]
created: |
---

# CHG-1498-ci-artifact-quota

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |

## Context

On 2026-09-17 the `PSP Build (native)` job went red on PR #1493 with **every build step green**:

```
PSP Build (native)  Upload EBOOT.PBP
##[error]Failed to CreateArtifact: Artifact storage quota has been hit.
Unable to upload any new artifacts. Usage is recalculated every 6-12 hours.
```

The full, TEST_MODE, card-render and golden EBOOTs had all been packed successfully; only the
publication step failed. The repo holds **1,235 artifacts totalling ~1.77 GB** against a **500 MB**
free-plan allowance, and the account's Actions artifact storage is shared, so the cap reddens *every*
PR — including unrelated ones — and reads like a code error in the diff that noticed it.

The cause is traffic, not size: `psp-build` publishes four artifacts on **every** run, PRs and main
pushes alike, while the only consumer of any of them is the `psp-boot` job, which is already gated
`github.event_name == 'workflow_dispatch' && inputs.run_smoke`. So the ordinary path uploaded binaries
nobody read, for 90 days, until the cap filled.

## Approach

- **Stop the growth**: the four `psp-build` uploads carry the *same* condition their only consumer
  already carries — `success() && github.event_name == 'workflow_dispatch'` — and every upload step
  (the `psp-boot` golden-frame artifact too) gets `retention-days: 3`. Growth is then zero on PRs and
  main pushes, and bounded on the manual dispatch that actually consumes the artifacts. Trade-off: the
  EBOOT is no longer downloadable from a PR run; run *Actions → CI → Run workflow* to get one. Nothing
  else changes — `psp-boot` still finds `EBOOT-TEST.PBP`, `EBOOT-GOLDEN.PBP` and `card-render-test`
  because it only runs on that dispatch.
- **Clear the backlog, repeatably**: `scripts/workflow/prune-artifacts.sh` deletes artifacts older than
  N days, **dry run by default**, `--apply` to delete, default `--older-than-days 3` to match the
  workflow's retention window (so it never touches an artifact the workflow is still keeping).
  A one-off manual prune would be unrepeatable; the script is the same decision the next time a change
  re-accumulates — and it is the only way to get under the cap *now*, since retention is not retroactive.
- Documented in `docs/project/WORKFLOWS.md` (`## CI Artifacts`).

## Tasks

- [x] Gate the four `psp-build` uploads on `github.event_name == 'workflow_dispatch'`
- [x] Add `retention-days: 3` to all five upload steps
- [x] Add `scripts/workflow/prune-artifacts.sh` (dry run by default)
- [x] Document the prune command in `docs/project/WORKFLOWS.md`
- [ ] Run the prune on the live repo (owner's call — it deletes artifacts)

## Verification

- [x] `.github/workflows/ci.yml` parses and every upload step reports its new condition/retention
      (5/5: four `psp-build` gated + `retention-days: 3`, `psp-boot` golden-frame `retention-days: 3`)
- [x] `prune-artifacts.sh` dry run against the live repo: **1,051 artifacts / 1,460.3 MB** older than
      3 days, which leaves ~310 MB — under the 500 MB cap
- [x] `--older-than-days 7` selects **643 artifacts / 848.6 MB**, which is *not* enough on its own to
      clear the cap (recorded so nobody assumes it is); `--older-than-days 2` selects 1,187 / 1,664.3 MB
- [x] `--apply` deliberately **not** run: nothing has been deleted
- [x] Unknown argument exits 2; `--help` prints usage
- [x] `bash scripts/check-chg-record.sh` passes
- [x] `bash scripts/check-context.sh` passes
- [ ] `make pre-merge-check` (no C change; the workflow and the script are not on the build path)

## Context sync

- [x] Yes — updated:
  - [x] `docs/project/WORKFLOWS.md` (new `## CI Artifacts` section: the prune command)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- The red check on PR #1493 was merged anyway, deliberately and with this evidence recorded on the PR:
  the substantive gates (Code Style, Semgrep, Asset Constraints, Unit Tests) were green and the compile
  was proven by the job's own successful build steps. That is not the failure mode to normalise — this
  change is what makes the next PR's `PSP Build` honest again.
- **Not done, on purpose**: a scheduled prune workflow (`schedule:` + this script). With uploads gated to
  dispatches and `retention-days: 3`, growth is bounded to a few MB per manual run, so a cron job would
  spend Actions minutes to delete nothing. Revisit if dispatches become frequent.
- Raising the plan (Pro/Team) also raises the storage allowance, but that is a spend decision and this
  change removes the need for it.
- `retention-days` is not retroactive: the 1.77 GB already stored stays until pruned. That is why the
  script is part of this change rather than a follow-up.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
