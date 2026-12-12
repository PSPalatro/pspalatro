---
type: change
status: archived
area: project
tags: [chg, main,self,description]
created: |
---

# CHG-1362-main-self-description

| Field | Value |
|-------|-------|
| Created | 2026-09-11 |
| Last updated | 2026-09-11 |
| Owner | build agent |
| Issue | #1362 |

## Context

`main` described itself wrongly in two places — both found while closing #1350.

**The SFO title doubled its `v`.** `Makefile:243` prefixed a literal `v` onto `git describe --tags --abbrev=0`, but the tag that command returns already carries one:

```
$ git describe --tags --abbrev=0 github/main
v0.14.2
$ git stash && make -s build-info                  # before the fix
  EBOOT title:  PSPalatro vv0.14.2-578-g04f6ffa9
```

So the XMB / `PARAM.SFO` title read `PSPalatro vv0.14.2`, where `AGENTS.md` documents `PSPalatro v0.14.2`. `build-info` was wrong twice over: doubled, and recomposed from `GIT_VERSION` (`v0.14.2-578-g04f6ffa9`) rather than the tag-only value actually handed to the packer — so `make` reported a title the build never produced.

**`AGENTS.md:119` named a retired branch.** The paragraph that defines "a fix is landed when it is reachable from the line you build from" listed `github/developer` among the integration lines. That line was retired in #1349 (merged `17d95503`), and `git ls-remote --heads github | grep developer` is empty. The rule agents are told to obey therefore mis-stated the topology it enforces.

## Approach

- **`PSP_EBOOT_TITLE`** — group the describe → short-hash → `dev` chain in a subshell, then strip one leading `v`. Left ungrouped (`A | sed 's/^v//' || B`) the `||` fallback becomes unreachable: `sed` exits 0 on the empty input a failed `describe` produces, so a tagless build would render `PSPalatro v`. Dropping the literal `v` instead would render the `latest` tag — which exists in this repo — as `PSPalatro latest`.
- **`build-info`** — echo `$(PSP_EBOOT_TITLE)`, the string the packer receives, instead of recomposing it from `GIT_VERSION`.
- **`AGENTS.md:119`** — drop `github/developer` and say it was retired in #1349, so the sentence still explains why the discipline exists.

Deliberately out of scope: reconciling the two versioning mechanisms. `VERSION` plus `make version`/`bump-*` exist only on `project-isolation/psp-self-contained`; `main` derives its version from `git describe`. That is a separate decision, recorded in #1362 and not attempted here.

## Tasks

- [x] Fix the doubled `v` in `PSP_EBOOT_TITLE`
- [x] Make `build-info` report the title the build actually packs
- [x] Drop the retired `developer` line from `AGENTS.md:119`
- [x] Verify `PARAM.SFO` `TITLE` in a built EBOOT

## Verification

- [x] `make -s build-info` — before `PSPalatro vv0.14.2-578-g04f6ffa9`, after `PSPalatro v0.14.2`
- [x] `PARAM.SFO` from a built `EBOOT.PBP` — `TITLE=PSPalatro v0.14.2`, parsed both from the loose file and out of the packed PBP; `DISC_VERSION=v0.14.2-578-g04f6ffa9` unchanged (single `v`)
- [x] Build passes (`make EBOOT.PBP`, exit 0)
- [x] Tests pass — `make test` is step 2 of `make pre-merge-check`, run on this commit
- [x] `bash scripts/check-chg-record.sh` — id identical across filename, H1 and INDEX row
- [x] `make pre-merge-check` — full gate run on this commit; result recorded in the PR
- [ ] Visual verification — N/A, title string only, no screen change

## Context sync

- [x] Yes — updated `AGENTS.md`, the closure-discipline paragraph this change corrects
- [x] No other context file changes: no file ownership, key path, layer or reference moved

## Notes

This came out of closing #1350: with that crash fix landed, the last items on the thread were main's own self-description errors.

The fix strips a leading `v` rather than assuming the tag style, because `git describe --tags --abbrev=0` returns whatever tag is nearest and `latest` exists as a tag here. A tag without the prefix (`0.14.2`) still renders as `PSPalatro v0.14.2`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
