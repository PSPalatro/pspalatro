---
type: change
status: archived
area: build
tags: [chg, derive,build,number]
created: |
---

# CHG-1401-derive-build-number

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

The build number is the one thing that tells you whether the EBOOT in your hand is old or new, and it decays silently. Measured on `main` at `f14227d6`:

    VERSION file       2457
    commits on main    2492
    make version       v2457_f14227d6   ->   EBOOT title "PSPalatro v2457"

26 commits have landed since the last bump (`ebc563af`, whose tree read 2461), and nothing went red when they did, because `make bump` is a manual `PREV+1`. Any tree off main therefore titles itself `PSPalatro v2457` — the same number the pre-#1386 build carries — so a launch, a screenshot, or a debug.log cannot tell the two apart. That is the property the build-number scheme was created to provide, failing in the direction it was meant to fix, and it is what the issue reported: *"sometimes the build appears to be a previous version but it remains v0.14.2 which is very difficult to understand."*

#1369 settled the immediate decay (`2456 → 2457`) and deliberately parked the mechanism, listing three candidates. This record answers that question.

## Approach

**The build number is the number of commits in the tree being built.**

    VERSION_BASE := $(shell git rev-list --count HEAD 2>/dev/null || echo "0")

Nothing is stored and nothing is bumped. On `main` the count can only go up — every merge, squash or not, adds at least one commit — so two different builds can never present the same number. Every worktree derives its own count from its own history, so no session has to remember anything before landing, and a session's number is correct from the moment it branches. It stays a bare integer, which is what the retired `VERSION` file held, minus the manual step that let it decay.

Change set:

- `Makefile` — `VERSION_BASE` from the commit count; the version-system comment block rewritten to the rule (including the touchpoints and why the number is not the same thing as the per-rebuild `__DATE__ __TIME__` stamp); `check_version` now guards the *history* rather than the file, so `make version` fails loudly on a checkout with no readable git history instead of quietly reporting 0; the `bump` target is retired to a stub that explains itself and exits 1.
- `VERSION` — deleted (`git rm`). There is nothing left to keep in sync.
- `tests/unit/Makefile` — its `VERSION_BASE` read `cat ../../VERSION`; it now uses the same `git -C ../.. rev-list --count HEAD`, so a host-test build stamps the same number as the EBOOT.
- `AGENTS.md` — the versioning section rewritten to the derived rule (the file previously stated that `VERSION` is a bare integer and the single source of truth, and that `make bump` moves it).
- `.github/PULL_REQUEST_TEMPLATE.md` — the "Version bumped if public behaviour/API changed" checklist item is dropped; there is no bump to remember.
- No CI job and no push-back commit. The only job that stamps an EBOOT already checks out with `fetch-depth: 0`; the two shallow jobs are the dispatch-only boot smoke (downloads a prebuilt artifact) and asset-validation (does not build).

Alternatives rejected:

- **Land-time bump job on `main`** — the run that merges builds the EBOOT from the tree *before* its own bump commit, so the artifact still ships the previous number. The confusion is relocated, not removed.
- **Bump-in-every-PR gate** — two sessions landing in parallel both write `PREV+1`; the second must bump again and re-run CI. With three live sessions that is the normal case, not the edge case.
- **The objection recorded in CHG-1369** — the commit-count option was rejected there as "what the retired `git describe` shorthand already did … rejected as hash-buried: the number has to be a plain integer a person reads". That is a claim about `git describe` output (`v0.14.2-570-g6bd0c898`, tag and hash glued into one string), not about the count: `git rev-list --count HEAD` yields `2492`. The retired shorthand printed a describe string; this prints a bare integer.

## Tasks

- [x] `VERSION_BASE` derived from `git rev-list --count HEAD` in the root `Makefile`
- [x] `VERSION` deleted
- [x] `bump` retired to a loud stub; `version` guarded on readable git history
- [x] `tests/unit/Makefile` switched off the VERSION file
- [x] `AGENTS.md` versioning section + PR template rewritten
- [x] confirm no other reader of the VERSION file survives
- [x] change record + INDEX row

## Verification

- `git grep -n 'VERSION file\|cat .*VERSION\|make bump' -- . ':!docs/changes' ':!Balatro V0.11'` → only the intentional mentions (the new `AGENTS.md` bullet and the `Makefile` stub/comment). No script, test, or workflow reads the file.
- `make -p | grep '^PSP_EBOOT_TITLE'` → `PSPalatro $(VERSION_TAG)`, with `VERSION_TAG` derived from `VERSION_BASE`; `make version` on the branch prints the tree's own count (`2492` before this record's commit, `2493` after — the number moving with the tree is the point, not a defect).
- `make -C tests/unit -n test_draw_ui | grep VERSION_SHORT` → `-DVERSION_SHORT=\"v2492\"`, i.e. the host-test build stamps the same number the EBOOT gets. Before the `tests/unit/Makefile` change it would have compiled `v0` against the deleted file.
- `make bump` → prints the retirement notice and exits 1 (it previously printed `✅ Version bumped … (committed — push when ready)` unconditionally, including on a commit the pre-commit hook had rejected).
- `make version` on a tree with no readable history → exits 1 with a message naming the cause, rather than reporting build number 0.
- `bash scripts/check-chg-record.sh` → exit 0.
- Not run: a full EBOOT build. The number reaches the artifact through the Makefile (`VERSION_BASE` → `VERSION_TAG` → `PSP_EBOOT_TITLE`), which is verified at that level rather than by reading `PARAM.SFO` back from a packed EBOOT.

## Context sync

- [x] Yes — `AGENTS.md`'s versioning section is the agent-facing statement of the scheme and was rewritten here; `docs/project/WORKFLOWS.md` needed no change (it documents no version command, and `make bump` appears nowhere under `docs/` outside the change records), and no key path or layer changed.

## Notes

- **The goldens see the number.** The menu (`src/ui/ui_menu.c:185`, top-right) and the splash (`src/draw_ui.c:756`, bottom-centre) draw the version label *into* the frame; the comparison, though, is a per-pixel tolerance compare, and the recorded frames were captured `98b09189` (2026-09-11 01:28), before the build-number scheme landed (`80e1d41d`, 2026-09-11 22:35), so they differ from what this tree renders. **Corrected 2026-09-13, after measuring:** not by enough to fail anything. `golden.json`'s `sha256` is a provenance self-check on the committed file, not a capture comparison, and the tolerance (≤8 per channel on ≥99.5% of pixels) absorbs the label — see CHG-1402 and `tests/integration/golden/README.md`. This change is in the same class, and a derived number makes the coupling permanent (it moves on every commit), so it was tracked as #1402, which measured the coupling and closed as not-a-defect: on build 2496 the menu is 16 pixels over tolerance out of a 652-pixel budget (40x headroom), the title 188 (3.5x), and the label-free `blinds` frame is byte-identical (0) — the control showing the label is the entire difference. A number change is therefore not a reason to regenerate a golden: the numbers and the reasoning are in CHG-1402 and `tests/integration/golden/README.md` ("The version label does not move the goldens"), and the pin this note first recommended was rejected there.
- **`make bump`'s phantom success is now impossible** rather than merely documented: the stub exits before it can print a success line for a commit that did not land. Its remaining trace is the note in CHG-1369.
- **The count is not a release number.** It says how far along the tree is; the commit hash in `GIT_VERSION` (`v2492_<hash>`) says exactly which code, and the main menu's `__DATE__ __TIME__` stamp distinguishes a rebuild of the same commit. Three different questions, three different fields — the menu shows the number and the stamp, `debug.log` shows all three.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
