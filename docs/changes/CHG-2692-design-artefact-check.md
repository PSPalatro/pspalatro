---
type: doc
status: done
area: project
tags: [design, workflow]
---

# CHG-2692-design-artefact-check

| Field | Value |
|-------|-------|
| Created | 2026-12-08 |
| Last updated | 2026-12-08 |
| Owner | build agent |

## Context

The retro of the felt work (#2688) found the environment already had the reviewable object —
`docs/design/wireframes/` — but nothing always-loaded pointed at it, and its status column had no
consequences. The timeline shows the cost: issue #2688 opened 2026-12-07 01:29, the build landed
2026-12-07 23:00, and the hardware defect (#2691, black band) was filed 2026-12-08 01:55 — the
prototype (`parked/2688-polar-splash`) arrived with the bug report, not before the build.

Two artefacts were `for approval`; a build could follow one and no gate noticed. A citation that
cannot be confirmed must not read as "it is fine".

## Approach

- One navigation pointer in `AGENTS.md` under **See also**: visual/feel/texture work agrees the
  artefact first, and the build follows a row whose status is **agreed**.
- `scripts/verify-design-artefact.sh` reads an `Artefact: <name>.html` line from the issue body or
  a comment (`--issue N`) or takes a name directly (`--artefact`), and judges the README row. Exit
  0 agreed, 1 not agreed / no row / no citation, 2 could-not-audit.
- The README records the citation convention and defines `agreed` as the build contract.
- The PR template asks for the citation on visual changes.
- `tests/unit/check_design_artefact_selftest.sh` (wired as `check-design-artefact` via
  `tests/unit/checks/design-artefact.mk`) runs the script against a temp README and a stub `gh`,
  so it joins the check-phase pool without the network.

The cost asymmetry itself (hand-patched wireframes) is #2530's job and is deliberately not
duplicated here.

## Tasks

- Added the `docs/design/wireframes/` pointer to `AGENTS.md`.
- Added `scripts/verify-design-artefact.sh` and its selftest.
- Added `tests/unit/checks/design-artefact.mk`.
- Recorded the `Artefact:` convention and status semantics in the wireframes README.
- Added the visual-change line to `.github/PULL_REQUEST_TEMPLATE.md`.

## Verification

- [x] Build passes (`make clean && make`) — N/A, docs and shell only; `make edit-gate` ok (0 suites, 1s)
- [x] Tests pass (`make test`) — `check-design-artefact` selftest passes all 11 cases; `make check-docs` ok; `check-chg-record.sh origin/main` ok
- [x] Visual verification (if UI change) — N/A, no rendered surface
- [x] `--artefact sidebar.html` exits 0 (agreed); `--artefact shop-overlay.html` exits 1 (for approval); `--issue 2688` exits 1 (no citation)

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

Follow-up worth its own ticket: the wireframe generator (#2530, draft PR #2544) is the other half
of the retro — making the reviewable object cheaper than the build. This change only makes the
agreed object reachable and its status binding.

Also observed while claiming: `scripts/issue-lease.sh` warns that `github/main` does not resolve
in this checkout because the clone names its remote `origin`. It fails open, so no action here, but
the shared mainline resolver and the checkout disagree about the remote name.
