<!-- Please describe the change in this PR and reference any relevant issues.
     Write `Closes #<n>` for the issue this PR fixes, so merging closes it. -->

## Description

What does this change do? Why is this needed?

Closes #

## Checklist
- [ ] Build succeeds locally and in CI (`make` or `make -C tests/unit`)
- [ ] C and Lua linters run and show no new errors (document any remaining warnings)
- [ ] If assets changed, `scripts/repack_love.sh` was run and verified
- [ ] Any added third-party binaries are documented with provenance and license
- [ ] Changelog entry added (if behaviour changed)
- [ ] Version label change reviewed: the build number is derived from git history, so nothing needs bumping — but it *is* drawn on the menu/splash, so regenerate the screen goldens if they are compared against this build
- [ ] Visual/feel change: the agreed artefact it follows is cited (`Artefact: <file>.html`) and `scripts/verify-design-artefact.sh --issue N` passes (or N/A — no rendered surface)
- [ ] Reviewer sign-off and basic smoke test on emulator

## How to test
- Steps to reproduce and verify the change locally.

## Execution evidence (required for functional claims)
Attach proof for any claim that the change "works"/"passes": build log (`make EBOOT.PBP` or host suite), boot log/marker, and a captured frame or golden diff where visuals changed. Code reads and reasoning are not functional verdicts.

- [ ] Build log attached
- [ ] Boot log / marker attached (or N/A with reason)
- [ ] Captured frame / golden diff attached (or N/A with reason)

## Notes for reviewers
- Anything specific to look for (platforms, known flaky tests, etc.)
