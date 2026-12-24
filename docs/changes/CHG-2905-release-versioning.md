---
type: doc
status: in-progress
area: project
tags: [release,versioning]
---

# CHG-2905-release-versioning

Issue: https://github.com/scotthawes/PSP-latro/issues/2905
Doc: `docs/project/RELEASING.md`

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

The tags read `v0.12 … v0.14.2` and then jumped to `v4468` — a build number in a semver
series. Both numbers were doing one job badly: the build number is the only one that
cannot decay, and the release version is the only one a person can talk about. The
retired semver scheme left no rule for what came next, so the first release in months
was tagged with a commit count.

## Approach

Keep both, and give each one source of truth it cannot drift from:

- **Build number** = `git rev-list --count HEAD`. Unchanged, in every label.
- **Release version** = an exact `vX.Y.Z` tag on HEAD, read by the Makefile. Nothing is
  stored in a file, so the release cannot disagree with its commit.

A tagged build presents as `v0.15.0 (4468)`; an untagged dev build keeps presenting as
`v4468`. `GIT_VERSION` stays space-free (`v0.15.0+4468_d02cae81`) because it names
`debug.log` and the golden provenance.

## Tasks

- `Makefile`: `RELEASE_TAG` from `git describe --tags --exact-match --match 'vX.Y.Z'`;
  `VERSION_TAG` composed from it plus the build number; `make version` prints both and
  says which is derived from what.
- `scripts/release.sh`: validates `vX.Y.Z`, refuses a version that is not greater than
  the newest tag, a dirty tree, a HEAD that is not `github/main`, or missing notes; tags
  **first**, then creates the release against the existing tag.
- `docs/project/RELEASING.md`: the scheme, the bump rule (MINOR for behaviour, PATCH
  for fixes, `1.0.0` = first non-beta), the no-binary rule and the tag order.
- `docs/README.md`: index row for the new doc.

## Verification

- [x] `make version` on the v0.15.0 tag prints `Release v0.15.0`, `Build 4468`,
      `Display tag v0.15.0 (4468)`; on an untagged commit it prints the old `vNNNN`.
- [x] Build passes (`make edit-gate` — build ok)
- [x] Tests pass (`make edit-gate` suites)
- [ ] Visual verification — the menu and splash draw the display tag, so a tagged
      build changes pixels there; goldens are skipped by standing instruction, so no
      frame was compared

## Context sync

- [x] No — change is internal to release procedure; `AGENTS.md` already carries the
      build-number rationale and `docs/project/RELEASING.md` now carries the release one

## Notes

The first release under the scheme was corrected by hand before this ticket: the
afternoon's `v4468` release and tag were deleted and recreated as `v0.15.0` on
`d02cae81`, so the series continues from `v0.14.2` instead of restarting at a commit
count.

**Tag order is not a style preference.** `gh release create --target <sha>` answered
`tag_name is not a valid tag` here until the tag had been pushed by hand; the script
therefore pushes the tag first and lets the release reference it (`--verify-tag`).

## See Also

- [[docs/project/RELEASING|Releasing]]
- [[docs/project/flip-runbook|The flip runbook]]
- [[docs/README|Documentation Map]]
