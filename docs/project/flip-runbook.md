---
type: doc
status: done
area: project
tags: [publication, release, runbook]
---

# The flip runbook

**Current** — the ordered procedure that publishes this repository as `PSPalatro`, one step at a
time, each ending in a check and each carrying a stated way back — or, in one case, the statement
that there is none. It creates no repository and pushes nothing; the act is the reader's.

The decisions are not made here. The destination is [#2606](https://github.com/scotthawes/PSP-latro/issues/2606)'s
map, the shape of the first commit is [#2613](https://github.com/scotthawes/PSP-latro/issues/2613)'s
squash, and the licence position is [#2615](https://github.com/scotthawes/PSP-latro/issues/2615)'s
all-rights-reserved. This document assumes them and says only what to type, in what order, and how
to know each step worked. It publishes with the tree, so its issue numbers point at the private
tracker until [#2614](https://github.com/scotthawes/PSP-latro/issues/2614) moves triage.

Ten steps. Nine say what to do when they fail. Step 8 says there is nothing to do.

## Before step 1: the counsel gate, and the frames decision

One is a gate. The other closed on 2026-12-03 and changes what the commands must say.

| Gate | What has to be true | How to confirm it |
|---|---|---|
| Counsel ([#2618](https://github.com/scotthawes/PSP-latro/issues/2618)) | The memo has been read by someone other than its author, and the read is recorded somewhere durable — that is the ticket's own closure condition. The terms statement, `PROVENANCE.md`, `NOTICE` and the README licence section carry the wording that was agreed. | `gh issue view 2618 -R scotthawes/PSP-latro --json state,closedAt` → `CLOSED`, and the recorded read is the one the ticket names |

**The frames are decided, and the tools do not default to the decision.** #2617 closed on
2026-12-03 with the record kept and the frames dropped, written up in
`docs/research/goldens-decision.md`: the public tree keeps `golden.json`, `README.md`,
`check_distinct.py` and `compare_frames.py` (4 files / 72,451 B) and carries none of the 68 frames
(19,301,167 B). The guard's goldens arm stays commented on purpose — the private tree keeps the
frames so a maintainer with a licensed copy keeps the local pixel gate — so the public shape is a
**flag, not a rule**, and every tool invocation below passes `--drop-goldens`. Without it the
snapshot carries 18.41 MiB that `NOTICE` line 20 denies.

The tools' own text has not caught up with the decision. `export_public_tree.py` still prints
`goldens deferred to #2617` in its manifest even when the flag is passed (measured at `f7b150c8`),
and `first_commit.py` still calls the arm "deferred". Neither line is a verdict: read the file list
and the counts. A follow-up corrects the text.

If #2618 is open, stop here. Nothing in steps 1–7 is destructive; nothing in step 8 can be undone.

## The steps at a glance

| # | Act | Undo | Human |
|---|---|---|---|
| 1 | Pre-flight: the line, the four gates, the two tool selftests | nothing changed | |
| 2 | Cut the snapshot | delete the directory | |
| 3 | Verify the snapshot against the tool and against its verdict | delete the directory | |
| 4 | Export the snapshot and run the doc gates inside the export | delete the directory | |
| 5 | Rehearse the push into a throwaway bare repo | delete the scratch repo | |
| 6 | Create `scotthawes/PSPalatro`, empty | `gh repo delete` — safe while empty | |
| 7 | Verify the remote is public, named, described, and empty | `gh repo edit`, or delete and recreate | |
| 8 | **Push `main`** | **none** | **yes** |
| 9 | Verify the public repo from a fresh clone, and prove `NOTICE` true | delete and disclose, or fix forward | |
| 10 | Confirm Actions and take the first CI run | close the PR; the commit stays | |

## Step 1 — Pre-flight on the private repo

Run from the primary checkout, with the tree clean. The point of the step is that the gates and the
snapshot judge **one commit**: the one on the remote.

```sh
git fetch --prune origin
git switch main
git merge --ff-only origin/main
test "$(git rev-parse HEAD)" = "$(git rev-parse origin/main)" && echo "one commit"

make check-no-game-assets
bash scripts/check-primary-checkout.sh
make check-docs
make check-host-tests-no-art
make -C tests/unit check-no-game-assets-selftest
make -C tests/unit check-export-public-tree
```

| Check | What it proves |
|---|---|
| `make check-no-game-assets` | Every tracked path is classified by the guard's table and none is game-derived. The table's canary is replayed first, so a table that has stopped matching is exit 2 (could-not-audit), never a pass. Measured at `f7b150c8`: `game-asset guard: 1711 tracked path(s) classified, none game-derived`. |
| `scripts/check-primary-checkout.sh` | The primary worktree is on `main`, so the tree being judged is the integration line and not a feature branch wearing it. `0` ok, `1` finding, `2` cannot judge. A detached HEAD is explicitly not judged — a CI checkout is detached by default. |
| `make check-docs` | The corpus is reachable from `docs/README.md`, every document is marked, every link resolves, every backticked repo path resolves; `docs/` carries no local absolute path, session id or agent handle; the public tracker document names nothing private. Measured at `f7b150c8`: 152 documents, 28/28 tracker-selftest verdicts. |
| `make check-host-tests-no-art` | A copy of the tree with the 20 pinned art files deleted still builds **every** host suite, from `assets/manifest.json` alone. This is the build promise a stranger gets; it is also the check that proves the suites do not quietly read art. Success line: `check-host-tests-no-art: PASS -- N test binaries built …`. |
| `make -C tests/unit check-no-game-assets-selftest` | The guard can still fail: it refuses the five groups (including after `git add -f` and a `git mv`), leaves `assets/originals/editions.png` alone, and treats an unreadable index as exit 2. |
| `make -C tests/unit check-export-public-tree` | The export tool can still fail: 25 arms, every one negative. |

The two selftests are not ceremony. A gate that has stopped refusing is indistinguishable from a
clean tree in every output a reader sees; these are the only checks that ask the gate to fail.

**If a check is red:** nothing has changed yet. Fix it on a branch, land it through a PR, return to
the top of this step. **Rollback:** none needed.

## Step 2 — Cut the snapshot

```sh
SNAP="$(mktemp -d)/first-public-commit"
python3 tools/first_commit.py --mode squash --ref origin/main \
        --drop-goldens --out "$SNAP" --apply
```

`--apply` is what builds; without it the tool prints the plan and writes nothing (7 s, and the plan
is worth reading once). `--drop-goldens` is not optional: without it the snapshot carries the 68
frames #2617 dropped and `NOTICE` denies. The tool writes a fresh repository — `git init`, one
commit, `git add -A -f`, the source commit's author and date inherited — so the head is deterministic
for a given source commit and message.

Measured at `f7b150c8` (2026-12-03, with the flag): 1 commit, 1643 tracked files, `.git` 5.09 MiB,
1632 blobs / 14.10 MiB of content, 1727 objects; 1687 paths excluded from the source history. The
history is not rewritten; it is absent by construction, because `git archive` carries no `.git`.

The commit message is the tool's default, `Initial public commit`, and it is permanent. #2613 fixed
the shape and left open what the first commit says about where the history went; pass `--message`
only if that has since been decided, and remember that changing it changes the head sha.

**If the tool exits 2:** nothing was built. It could not source the rule table, the canary failed,
`--out` was not empty, or the ref did not resolve. Read the reason; do not pass `--force` to get
past it. **If it exits 1:** the repository was built and is not publishable — go to step 3.

**Rollback:** `rm -rf "$SNAP"`. Nothing outside that directory exists yet.

## Step 3 — Verify the snapshot

The tool's own verdict is the check, quoted exactly, not a reassurance. These three lines must be
the last thing it prints:

```
verdict: ok — no excluded path in the tree, no excluded blob in the object graph,
         the archive's sha256 is absent, and the ticket's log pathspec is empty.
```

and the block above it must read zero on every lane:

```
tree paths          1643 tracked, 0 refused
object graph        1727 object(s), 1643 distinct historical path(s), 0 refused
excluded blobs      1255 known from source, 0 survive, 13 shared with a permitted path
archive sha256      2 archive(s) known, 0 present among 1632 blobs
log pathspec        0 commit(s)
log game_love       0 commit(s)
```

The tool prints the ticket's four-path pathspec after that count; the count is the check, and the
independent form of it is the last command below.

The 13 shared blobs are not survivors: they are bytes an excluded path once carried and a permitted
path also carries (`assets/settings.ini` is a build input). The number to read is `0 survive`.

Then check the same four claims independently, because the tool is the measurement and these are
the control on the measurement:

```sh
bash scripts/check-no-game-assets.sh --root "$SNAP"
git -C "$SNAP" rev-list --count --all
git -C "$SNAP" for-each-ref --format='%(refname)' refs/heads
git -C "$SNAP" ls-files tests/integration/golden | wc -l      # 4 — map and harness, no frames

# The four paths the exclusion removed. They are gone; the pathspec still names them,
# which is the point — a log that answers nothing is what proves they are not there.
GONE=( 'Balatro V0.11/game.love' 'game_unpacked/*' '*.love' 'assets/originals/atlases/*' )   # the removed set
git -C "$SNAP" log --all --format=%H -- "${GONE[@]}"
git -C "$SNAP" rev-list --all --objects | grep -Ei '\.(love|vpk|lua|ppst)$' || echo "no such object"
```

Expected: the guard reports 1643 classified and none game-derived; `1`; exactly `refs/heads/main`;
`4` under `tests/integration/golden` (the map, its README and the two harness scripts); no output
from the log; `no such object`. The tree tracks no Lua and no save state, so a hit on either arm is
a finding, not a false positive.

The archive hashes, recomputed from the snapshot's actual blobs rather than trusted from the report:

```sh
for oid in $(git -C "$SNAP" cat-file --batch-all-objects --batch-check='%(objectname) %(objecttype)' \
             | awk '$2=="blob"{print $1}'); do
  git -C "$SNAP" cat-file blob "$oid" | shasum -a 256
done | grep -E '8dc1b97f|0e3ad060' || echo "neither archive's sha256 is present"
```

The two prefixes are the licensed archive's own digests, as the tool reported them: `8dc1b97f…`
was at `build/deploy/PSP/GAME/PSPALATRO/game.love` in history, `0e3ad060…` at
`Balatro V0.11/game.love`. Expect the `echo`.

**If the verdict is findings, or the independent checks disagree:** do not proceed. The finding
names a path or a blob; fix it at the source — the guard's rule table, the provenance verdict, or
the tree — not in the snapshot. **Rollback:** `rm -rf "$SNAP"`; the source tree was never touched.

## Step 4 — Export the snapshot, and judge the export from inside it

`tools/export_public_tree.py` builds the tree a second way, independently of `first_commit.py`: a
`git archive` of the snapshot's one commit, with the guard's rules re-parsed and its canary replayed.
Run the snapshot's own copy against the snapshot:

```sh
EXPORT="$(mktemp -d)/public-tree"
(cd "$SNAP" && python3 tools/export_public_tree.py HEAD "$EXPORT" --drop-goldens)
```

`--drop-goldens` again, for the same reason as step 2: the export must be asked the same question.
Over this snapshot it has nothing to remove, because the snapshot was already cut with the flag.

Expected, and the reason the two agree: both tools read the same `classify()` arm table and both
were given the same flag.

```
files               1643
removed             0 path(s), 0 B
findings            none — every path under a guarded directory is classified
references to removed paths — 0 line(s) in 0 document(s)
verdict             ok — nothing unclassified, nothing live points at a removed path
```

The manifest's `goldens` line still reads `deferred to #2617` even with the flag — the tool's text
predates the decision (step 2 names the follow-up). It is not the verdict: the check that the frames
went is `removed 0` on a snapshot that has 4 files under `tests/integration/golden`, not 72.

`removed 0` is the correct answer here, not a no-op: the snapshot has already had the exclusions
applied, so the export has nothing left to refuse. If it reports a removal, the two tools disagree
about the rule table and the snapshot is not the tree you think it is.

Now the doc gates **inside the export**. This repository's own lesson is that a gate run in the
worktree passes for the wrong reason: the worktree has files the published tree does not, and the
gate that should have failed reads the ones that are missing as present.

```sh
python3 "$EXPORT/scripts/check-doc-index.py" --root "$EXPORT"
python3 "$EXPORT/scripts/check-public-tracker.py" --selftest
python3 "$EXPORT/scripts/check-public-tracker.py"
bash "$EXPORT/scripts/check-context.sh"
```

Expected: `docs corpus ok` on the exported file count; `ok` from the tracker scan; `Context check
passed`. Measured on an export of `f7b150c8`: 152 documents, every link and backticked path
resolving.

Every doc gate runs here, including the portability lint:

```sh
python3 "$EXPORT/scripts/check-docs-portable.py" --root "$EXPORT"   # ok, N files
python3 "$SNAP/scripts/check-docs-portable.py" --root "$SNAP"       # ok, the same bytes
```

The export carries no `.git` by construction. Until #2652 the lint answered `nothing judged` there —
exit 2, which reads as a pass and is not one — so the runbook told you to run it on the snapshot
instead. It now walks a plain directory, so the gate judges **the tree that ships** rather than a
repository that happens to hold the same bytes.

**If a doc gate is red:** the finding names a live document and a path. Fix the document in the
private tree, land it, and re-cut the snapshot — the snapshot must be cut from the landed tree, not
patched in place. **Rollback:** `rm -rf "$EXPORT"` (and `$SNAP` if you are re-cutting).

## Step 5 — Rehearse the push

```sh
REH="$(mktemp -d)/rehearsal.git"
git init -q --bare "$REH"
git -C "$SNAP" push "$REH" main
git --git-dir "$REH" for-each-ref --format='%(refname)'
test "$(git --git-dir "$REH" rev-parse main)" = "$(git -C "$SNAP" rev-parse HEAD)" && echo "same commit"
rm -rf "$REH"
```

Expected: exactly one ref, `refs/heads/main`, and the same commit. This proves the push offers one
branch and no claim ref — the refspec is `main`, not `--all`, `--mirror` or `--tags`. It does not
test GitHub credentials, policy or size limits; those are step 8's.

**If more than one ref arrives:** the refspec is wrong. Stop and fix it. **Rollback:** `rm -rf "$REH"`.

## Step 6 — Create the repository

`gh repo create` is authorised. `--push` is not, and its absence is the whole separation between
this step and the next.

```sh
gh repo create scotthawes/PSPalatro \
  --public \
  --description "Balatro's game loop reimplemented in C for the PlayStation Portable — content-complete, release-incomplete. No game assets: supply your own copy." \
  --source "$SNAP" \
  --remote public
```

No `--push`. The repository is created empty, and `--source` adds the `public` remote to the
snapshot without sending anything. `--description` is the front-page sentence a reader gets before
the README; it must not claim a licence, a release or a working build without the game.

Topics, matching the private repository's set so the two describe the same work:

```sh
gh repo edit scotthawes/PSPalatro \
  --add-topic balatro --add-topic c --add-topic game-development \
  --add-topic homebrew --add-topic psp --add-topic pspdev --add-topic pspsdk
```

**If the name is taken, or the visibility is wrong:** nothing has been published; the repository is
empty. **Rollback:** `gh repo delete scotthawes/PSPalatro --yes` — safe only while it is empty.

## Step 7 — Verify the empty remote

```sh
gh repo view scotthawes/PSPalatro --json name,visibility,isEmpty,description,repositoryTopics
git -C "$SNAP" remote -v
git ls-remote public | wc -l
```

Expected: `"visibility":"PUBLIC"`, `"isEmpty":true`, the description above, the seven topics; the
`public` remote pointing at `https://github.com/scotthawes/PSPalatro.git`; and `0` lines from
`ls-remote`. That last one is the point: an empty remote prints nothing. If it prints a ref,
someone has pushed, and the delete-and-recreate escape is already gone.

**Rollback:** `gh repo edit` for a wrong description or topic; delete and recreate for a wrong name
or visibility, while still empty.

## Step 8 — Push `main` — the irreversible line

This is the only step with no rollback. Everything before it is a local directory or an empty
remote; everything after it is public.

```sh
git -C "$SNAP" push --set-upstream public main
git ls-remote public refs/heads/main
git -C "$SNAP" rev-parse HEAD
```

Expected: `* [new branch]      main -> main`, then the same sha from both of the last two commands.
The refspec is `main` — never `--all`, `--mirror` or `--tags`. That is what keeps the 53 claim refs
on the private remote (#2622); the public repository receives one branch and nothing else.

**Rollback: none.** Deleting the repository does not un-publish what was pushed: GitHub may retain
objects it no longer serves, and the commit is reachable to anyone who fetched, forked, cloned or
cached it in the interval. The mitigation is steps 1–7, not a command here. If you have reached this
line with a doubt, go back; a doubt resolved after the push is a disclosure.

## Step 9 — Verify the public repository, and prove `NOTICE` true

In a fresh clone, not in the snapshot — the snapshot is the thing being checked.

```sh
PUB="$(mktemp -d)/PSPalatro"
git clone --no-local https://github.com/scotthawes/PSPalatro.git "$PUB"
cd "$PUB"

git rev-list --count HEAD                        # 1
git ls-remote --heads origin                     # exactly refs/heads/main
git ls-remote origin 'refs/heads/claims/*'       # nothing

# The four paths the exclusion removed (as in step 3): still named, still empty.
GONE=( 'Balatro V0.11/game.love' 'game_unpacked/*' '*.love' 'assets/originals/atlases/*' )   # the removed set
git log --all --format=%H -- "${GONE[@]}"
git rev-list --all --objects | grep -Ei '\.(love|vpk|lua|ppst)$' || echo "no such object"
```

Then the archive digests, against the clone's own objects — the same two-prefix grep as step 3,
run from `$PUB`. A fresh clone holds the pushed objects and no others, so this is the strongest
statement the public side can make: neither archive's sha256 is among them.

Now the notice. `NOTICE` makes four checkable negative claims and two positive ones; run them
against the tree the clone actually has:

```sh
git ls-tree -r --name-only HEAD > "$PUB.tree"

grep -E '(^|/)LICENSE$'                    "$PUB.tree" || echo "no licence file — withdrawn, as NOTICE says"
grep -Ei '\.(lua|love|ppst)$'              "$PUB.tree" || echo "no Lua, no archive, no save state"
grep -E '^(assets/originals/(atlases|textures)/|docs/images/)' "$PUB.tree" \
                                           || echo "no derived art, no screenshots"
git ls-tree -r --name-only HEAD -- tests/integration/golden | wc -l   # 4 — map and harness
git ls-tree -r --name-only HEAD -- tests/integration/golden | grep -Ec '\.(raw|png)$'   # 0

git ls-tree -r --name-only HEAD -- assets/runtime/fonts | wc -l        # 6 — recorded unresolved
git show HEAD:NOTICE | grep -n 'make assets-from-game'
git show HEAD:CONTRIBUTING.md | grep -n 'Copyrighted assets'
```

The frame count is the one that would have failed before #2617 closed. `NOTICE` denies carrying a
capture of the rendered game; the 68 frames were exactly that. The decision kept the map and the
harness and dropped the frames, so `4` and `0` are the two numbers that show the decision was
applied — `72` and `68` are the failure.

CI state, before the first run exists:

```sh
gh api repos/scotthawes/PSPalatro/actions/permissions     # {"enabled":true,…}
gh api repos/scotthawes/PSPalatro/actions/workflows \
  --jq '.workflows[] | "\(.name)\t\(.state)"'             # CI	active
```

A new public repository has Actions on by default; the private repository's `enabled:false` is a
per-repository toggle, not an account block (#2610). The workflow that ships is
`.github/workflows/ci.yml`, five jobs — lint, docs, host unit suite, shadow guards, cold clone — and
its only trigger is `pull_request`. **The push in step 8 therefore creates no run.** `NO RUNS` after
the push is the workflow's design, not a failure; step 10 is what produces the first run.

**If a game blob, an archive digest or a golden frame is present:** delete the repository
immediately and treat the object as disclosed — this is a fix-forward-by-deletion, not a rollback.
**If only the notice wording is wrong:** fix it in a PR; the tree stands.

## Step 10 — The first CI run

```sh
cd "$PUB"
git switch -c proof/first-ci
git commit --allow-empty -m "chore: prove CI runs on the public repository"
git push -u origin proof/first-ci
gh pr create --repo scotthawes/PSPalatro \
  --title "Prove CI runs" --body "Empty commit; the workflow triggers on pull_request only (#2610)."
python3 scripts/check-ci-runs.py --pr <N>
```

`check-ci-runs.py` asks the API for a run object against the PR's head sha and gives one of `RAN
PASS`, `RAN FAIL`, `PENDING`, `NO RUNS`, `UNKNOWN`. At least one check must exist for the PR to be
worth merging. If it reports `NO RUNS`, the tool prints the four causes it has already ruled out;
the known one here is the trigger — a branch push alone produces nothing.

A red run at this point is the public tree's first finding, not a rollback trigger. Three known
ones, all older than the flip: `check-golden-json-style` fails the host suite under the pinned
clang-format when a record is present (#2605, and the unit job does not install clang-format);
`make landing-gate` cannot pass in a public clone — it needs a deployed runtime for pixels, and
stage C asserts Actions is *disabled* (#2589); and `check-ci-runs --expect disabled` is now wrong
by construction. They are one small PR each; none is a reason to unpublish.

**Rollback:** close the PR. The empty commit stays in the public history, where it is harmless and
visible; a force-push after publication would not remove it from anyone who already fetched.

## Syncing later private changes to the public repo

Prepare a sync PR in a clone whose remote points at the current public repository
(`https://github.com/PSPalatro/pspalatro.git`; canonicality is by URL, not by the
remote's name) — or pass `PSP_LATRO_REF=<public main ref>` to
`scripts/doc-status.py` and `tests/unit/check_suite_erosion.sh`. In a
private-clone worktree the mainline checks resolve the private `origin/main`, so
public-branch checks can falsely fail with private-only suites or a private
freshness stamp.

Keep the public tree's own adaptations when syncing: the exported tree drops
golden frames and game art, so preserve the public `golden.json` snapshot markers
and the art-absent skips in the host checks. Run the public host suite with
`make -C tests/unit run PUBLIC_CI=1` (or let public Actions run on the PR).

## What the flip does not do

- **It does not touch the private repository's history.** 4,076 commits (measured at `f7b150c8`)
  stay where they are, including the four that carried `game.love`. Whether the private archive is
  ever rewritten is #2613's open sub-question; nothing here does it.
- **It does not migrate issues or pull requests.** 33 open issues and the merged PR history stay in
  the private tracker; the public tracker starts empty. That checklist is #2614's.
- **It does not archive or delete the private repository.** It stays the asset store and the
  record.
- **It does not publish a build.** No tag, no release, no PBP; the destination is legibility, not
  distribution.
- **It does not rename the corpus.** The repository is `PSPalatro` and the module name already is
  `PSPalatro`; the README's title line still reads `PSPalatro`. If the rename is wanted at the
  flip, it is a docs PR before step 2 — the snapshot cannot be edited in place.
- **It does not make a pixel claim.** The public tree carries the golden map and the harness, not
  the frames (#2617), so a fork's PR can judge the map and must report the pixels as
  `NOT RECORDED` — never as green. Parity is claimed through the docs and the unit suites.
- **It does not make the local gate agree with the new CI state.** Stage C of the landing gate
  asserts Actions is off, and three documents say there is no CI; both become wrong on publication
  and are fixed by PR (step 10 names the gate, #2610 names the workflow).
- **It does not prove the build for a stranger end to end.** `check-host-tests-no-art` proves the
  host suites; the EBOOT build with a stranger's own `game.love` is #2616's promise and a manual
  run, not a step here.

## Measurements this runbook quotes

Dated, and repeated here so a reader can tell a measurement from a memory. Re-measure before
quoting them elsewhere; the tree moves. The flip will be cut after this document lands, which adds
three files to the tree (the runbook, its change record and its index row): every file count below
is 3 lower than the same command prints once this branch is merged.

| Figure | Value | Where and when |
|---|---|---|
| Tracked paths (private tree) | 1,711 | `git ls-files \| wc -l`, `f7b150c8`, 2026-12-03 |
| Source commits discarded by the squash | 4,076 | `first_commit.py` plan, same commit |
| Snapshot with `--drop-goldens` | 1 commit, 1,643 files, 1,632 blobs, 5.09 MiB `.git` | `first_commit.py --apply`, same commit |
| Excluded blobs | 1,255 known from source, 0 survive, 13 shared | same run |
| Archive digests | 2 known, 0 present | same run, `8dc1b97f…` and `0e3ad060…` |
| Exported tree | 1,643 files, 14.11 MiB, 0 removed, 0 findings | `export_public_tree.py HEAD --drop-goldens`, same commit |
| Golden record | 68 frames dropped; 4 files / 72,451 B remain | `docs/research/goldens-decision.md`, same commit |
| Documents | 152 reachable | `check-doc-index.py`, same commit |
| CI | 1 workflow, 5 jobs, `pull_request` only | `.github/workflows/ci.yml`, same commit |

## See also

- [Documentation map](../README.md)
- [Change records](CHANGE_RECORDS.md)
- [Git workflow](GIT_WORKFLOW.md)
