---
type: change
status: archived
area: project
tags: [chg, golden,check,integration,ref]
created: |
---

# CHG-1606-golden-check-integration-ref

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |
| Issue | #1606 |

## Context

`make test` was red in every checkout whose GitHub remote is not *named* `github`.

`tests/unit/check_golden_fixtures.py` -- the anchor half landed by #1534 -- defaulted `--integration` to the string `github/main` and resolved it through `scripts/lib/mainline.sh`. Where that name does not resolve, the check failed the whole host suite:

```
--- Checking golden anchors (#1534) ---
  FAIL could not judge the anchors: 'github/main' does not resolve in this checkout.
       A missing integration ref is not a diverged anchor — nothing was judged
make[1]: *** [check-golden-fixtures] Error 1
```

Reproduced here rather than taken on report, in a clone of this tree whose only remote is `origin` pointing at `https://github.com/scotthawes/PSP-latro.git`:

```
$ python3 tests/unit/old_checker.py            # tests/unit/check_golden_fixtures.py @ 7faaf672
--- Checking golden anchors (#1534) ---
  FAIL could not judge the anchors: 'github/main' does not resolve in this checkout. ...
RC=1
```

Two things made this the wrong default rather than an unlucky one:

1. **It contradicted the repo's own rule.** #1559 landed `scripts/lib/mainline.sh` and `docs/project/GIT_WORKFLOW.md` saying the *URL* is what makes a remote the integration line, not its name. A default of `github/main` re-introduced exactly the assumption that helper exists to remove, and it failed closed on a convention instead of on a fact. The same file's own docstring already carried the #1559 discipline — "a missing integration ref is not a diverged anchor" — while the exit code said the opposite.
2. **The lane that owned it could not see it.** CI checks `actions/checkout` out, where the remote is `origin` and the ref is fetched under the name the job gives it, so the authoring lane stayed green while the board's default checkout (`~/projects/psp-latro`, the tree every kanban worker gets a worktree from), CI's own checkout, and every parallel worker's worktree went red on `make test`. A gate that is red for everyone except the person who wrote it is a gate that gets bypassed.

## Approach

Three changes, all in `tests/unit/check_golden_fixtures.py`, plus the self-test that pins them:

- **The integration ref is resolved, not assumed.** `--integration` now defaults to `None`. With no ref named, the check tries, in order: every remote whose URL is the canonical repository (`github.com/scotthawes/PSP-latro`, https or ssh form) as `<remote>/main` — the URL is the fact — then the names the repo documents (`github/main`, `origin/main`), each resolved through `mainline_full_ref` so a shadowed name is never judged (#1470). A candidate whose remote is *not* the canonical repository is still usable but says so on the line, the same caution `scripts/check-mainline-checkout.sh` prints.
- **No ref at all is a skip, not a failure.** When nothing was named and nothing resolves, the check prints a `WARN ... SKIPPING the anchor comparison`, names the refs it tried, and exits 0. The runtime-free checks that do not need the line (sweep coverage, the recorded tolerance/ratio, the seed) still run. The final `NOTE` says outright that no anchor was judged, so an empty anchor section in a CI log cannot be mistaken for a pass.
- **A ref the caller *named* that does not resolve is still a failure.** That is a caller error and silence there would hide a typo'd gate; the distinction is deliberate and the self-test pins both halves. What changed is the *default*, which is what `make test` takes.
- **The self-test stopped reading a remote's name too, which the first attempt did not.** It computed `TIP`/`OLD` from `github/main` and passed `--integration github/main` to five of its own cases, so in an origin-only checkout those fixtures came out empty and nine of its cases failed: `make test` was red in a *second* place, and only running the acceptance case end to end showed it. It now resolves the line the way the checker does (`github/main`, then `origin/main`), runs those cases through the default path, and builds each scratch checkout with `git clone --shared --no-checkout` so the anchor commits are present whatever the branch is based on — a `fetch HEAD` silently omits `github/main` on a branch that is behind it, and every case would then fail for the wrong reason.

Deliberately not done:

- **No fall-through to an arbitrary remote's `main`.** A checkout whose only remote is a mirror would otherwise get its goldens judged against a line that is not the integration line — the wrong verdict this repo keeps paying for (#1318). It gets the skip instead.
- **`AGENTS.md`** already says the anchor must be "reachable from the integration line", which stays true; the resolution order lives in the checker's docstring and here. (The write to `AGENTS.md` was not made — the file is agent-instruction-protected — so this record is where the rule is written down for now.)
- The `make golden-update GOLDEN_SCREENS=…` form `fail()` printed when an anchor commit is missing *was* fixed to the derived `GOLDEN_UPDATE_ARGS='--screens "…"'` form (#1602 corrected the ledger's note and `AGENTS.md`, not this message). Verified with `make -n`, below.

## Tasks

- [x] Reproduce the defect in a clone whose GitHub remote is named `origin`
- [x] Resolve the integration ref by URL, then by the documented names, never by one hardcoded name
- [x] Skip with a loud warning when nothing resolves (and say that nothing was judged), while an explicitly named unresolvable ref still fails
- [x] Self-test cases for each half, with the pre-fix failure reproduced as a control
- [x] Fix the `GOLDEN_SCREENS=` re-record command in the missing-anchor failure message

## Verification

All measured on this branch (worktree `t_57699ae3`, base `7faaf672`).

**The check itself, in the authoring worktree** — the anchors still judged, now with their provenance stated:

```
$ python3 tests/unit/check_golden_fixtures.py
  integration: github/main (refs/remotes/github/main) @ 7faaf672 — github -> https://github.com/scotthawes/PSP-latro.git (the canonical repository, by URL)
  ok   title: anchor 6bd0c898 (git-describe string, distance from the last tag) — 370 commits behind
  ...
  NOTE fixtures verified, anchors judged, and no frame was compared against a build here.
RC=0
```

**The acceptance case: a clone whose only remote is `origin`.** A clone of this tree with its single remote re-pointed at the canonical URL and `refs/remotes/origin/main` placed at the tip (`git clone` + `git remote set-url origin https://github.com/scotthawes/PSP-latro.git` + `git update-ref refs/remotes/origin/main <tip>`) — the shape of the board's default checkout, real record and real fixtures:

```
$ make -C tests/unit check-golden-fixtures
  integration: origin/main (refs/remotes/origin/main) @ 7faaf672 — origin -> https://github.com/scotthawes/PSP-latro.git (the canonical repository, by URL)
  ok   title: anchor 6bd0c898 ... — 370 commits behind
RC=0
```

and the same clone with the pre-fix checker, which is the red the issue reported:

```
$ python3 tests/unit/old_checker.py
  FAIL could not judge the anchors: 'github/main' does not resolve in this checkout. ...
RC=1
```

**The self-test, 14 checks → 28.** `bash tests/unit/check_golden_fixtures_selftest.sh` → **28 checks, 28 passed**. The new ones build scratch repos that differ only in what they name their remote and what that remote's URL is, and pass the synthetic record in:

| case | result |
|------|--------|
| only remote is `origin` at the canonical URL | rc 0, `integration: origin/main`, judged |
| the same checkout with the old hardcoded default (`--integration github/main`) | rc 1, "could not judge" — the defect, reproduced in the same environment |
| remote named `gh` (neither documented name), canonical URL | rc 0, `integration: gh/main` — resolved by URL |
| auto-resolved, anchor off the line | rc 1, "is NOT an ancestor of" — resolution did not disarm the check |
| no integration ref at all, none named | rc 0, `WARN ... SKIPPING the anchor comparison`, no `FAIL`, `NO anchor was judged` |
| no integration ref at all, one named explicitly | rc 1 — caller error stays a failure |

**The corrected re-record command**, by `make -n` (the standard #1602 set for exactly this class of instruction):

```
$ make -n golden-update GOLDEN_UPDATE_ARGS='--screens "menu:0"'
GOLDEN_RUNTIME="..." bash scripts/golden-update.sh --screens "menu:0"
```

**`make test`, end to end in both checkouts** — the acceptance criterion:

| tree | the line it resolved | `make test` |
|------|----------------------|-------------|
| this worktree (`github` remote at the canonical URL) | `github/main` @ `61eefd54` | **rc 0** |
| a clone of this branch whose only remote is `origin` at the canonical URL | `origin/main` @ `61eefd54` | **rc 0** |

Each log prints the checker's own resolution line — `integration: github/main (refs/remotes/github/main) @ 61eefd54 — github -> https://github.com/scotthawes/PSP-latro.git (the canonical repository, by URL)`, and `origin/main … origin -> …` in the clone — together with `integration line here: …` from the self-test. The same two trees resolve *different* refs and both reach `=== 28 checks: 28 passed, 0 failed ===`.

## Context sync

- [x] `tests/unit/check_golden_fixtures.py` — docstring carries the why (the URL rule, the skip's exit code, and which failure is still a failure)
- [ ] `AGENTS.md` — not written (the file is agent-instruction-protected in this session); the golden bullet's "reachable from the integration line" stays true, and the resolution order is recorded here and in the checker
- [x] No build/test/deploy command changed for a user, so `docs/project/WORKFLOWS.md` is untouched

## Notes

- The class worth remembering is not "a hardcoded ref name". It is that the *default* is the gate everyone else runs. A default that encodes the author's checkout is green exactly where it was written and red everywhere else, and the author's own lane is the last place the failure shows up. The first version of this change had that shape twice over: the checker's default was fixed, the diff read correctly, every command was run — in the authoring worktree, where `github/main` resolves. `make test` in the origin-only clone failed with nine self-test cases, because the self-test carried the same hardcoded name. It was the acceptance case the issue asked for that found it, not the review of the change.
- The check's diagnostic and its exit code disagreed for three months of commits: it printed "a missing integration ref is not a diverged anchor" and then failed on exactly that. Splitting them makes both halves assertable — a missing ref is a skip with a warning, a diverged anchor is still a failure — and the self-test now pins both.
- One thing this does *not* fix, and should be said plainly: in a checkout with no canonical remote, `make test` is now green while the anchors are unjudged. That is the trade the issue asked for (a missing ref is not a verdict), and it is why the skip is loud, names what it tried, and prints a final NOTE saying no anchor was judged — a silent skip would be worse than the red it replaced.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
