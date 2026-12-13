---
type: doc
status: done
area: project
tags: [assets, change]
---

# CHG-2613-export-public-tree

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-11-29 |
| Last updated | 2026-12-02 |
| Owner | build agent |

## Context

#2613 asks what the first public commit contains, and the map's every other answer —
#2609's exclusions, #2617's goldens, #2611's scrub, #2616's build promise — assumes a tree
exists to judge. Nothing built one: the exclusions were a shell check that *refuses* (a
pre-commit lane), and a refusal tells you a path is game-derived only once you have already
staged it. To see the public tree, someone had to delete 42 files by hand from a copy and
then read the result, which is a rehearsal that cannot be repeated and cannot be diffed.

Two properties had to be structural rather than promised:

- **No history.** A checkout carries `.git`; only `git archive` produces the tree alone.
- **No second copy of the rule table.** #2609 decided the exclusion is path-based and lives
  in `scripts/check-no-game-assets.sh`. An export that restated those four groups would
  drift from the gate that runs at merge time, and the drift direction would be silent
  under-refusal — the exact failure #2609 exists to remove.

## Approach

- **`tools/export_public_tree.py`** — `git archive <ref>` into `--out`, then apply the
  exclusions, then report. The archive is read as a tar (`size`/`mode` per member) so the
  manifest and the extracted tree are measured from the same listing, and the two are
  cross-checked at the end; a disagreement is could-not-audit. Extraction uses
  `filter="data"`, a non-regular member (symlink, device) is could-not-audit, and a `.git`
  in the output is could-not-audit.
- **The rules are parsed out of the guard.** `classify()`'s `case` arms are read from
  `git show <rules-ref>:scripts/check-no-game-assets.sh`, with bash glob semantics
  (`*` crossing `/`, case-insensitive by the guard's own `tr`, brace expansion) and a
  pattern validator that refuses anything that is not a plain glob rather than
  interpreting it loosely. The guard's own `CANARY_DERIVED` / `CANARY_OURS` paths are
  parsed with the table and replayed in both directions: a derived path must be refused,
  and `assets/originals/editions.png` must not be. A table that fails either is exit 2.
- **`--rules-ref` exists for one window only.** The guard is on `origin/prototype/2609-guard`
  and has not merged to `main` (#2609 merges with the exclusion, so `main` never carries
  the art and the guard at once). The export fails closed when the table is absent at the
  requested ref and names the flag; the manifest always prints which ref and blob it used,
  so the workaround cannot be mistaken for the shipped rule.
- **#2617 is a flag, not a rule.** The goldens arm is commented out in the guard by
  decision. The exporter reads that commented arm, holds the group at the door when
  `--drop-goldens` is absent, prints the size of what it is not removing and the ticket it
  is waiting on, and refuses `--drop-goldens` outright if no arm can be sourced (a guessed
  glob would either under-refuse or take the harness with the record). If the arm is
  uncommented, the group is refused either way and the manifest says the arm is live.
- **A path nobody classified is a finding, not a pass-through.** Everything under
  `assets/`, `docs/images/` and `tests/integration/golden/` must be either refused by a
  rule or covered by a #2607 verdict, and the verdict table carries its citation. The two
  entries #2609 left open — `guidb/*.json` (§6.2) and `assets/runtime/fonts/*` (§6.5) —
  pass but are listed under "open decision attached" rather than folded into the clean set.
- **The tool also says what would break.** A reference scan over the exported text reports
  `file:line` for every mention of a removed path, split by strength (a markdown target
  that resolves onto a removed path is a broken link; a bare name is a mention) and by
  bucket (a live document, a change record or archive page where naming the file is the
  point, and code/build where #2616's local-copy contract means the path is expected to be
  absent). `assets/originals/expected.sha256` is allow-listed by name — it is the
  derivation recipe and lists the set deliberately.
- **`tests/unit/export_public_tree_selftest.py`** (23 arms, wired as
  `make check-export-public-tree`) — every arm is negative: an unclassified path under
  `assets/` exits 1, a live embed of a removed file is a broken link, `--drop-goldens`
  removes the frames and keeps the harness, a missing table, a broken canary and a missing
  #2617 arm all exit 2 having written nothing, and the output directory cannot be the repo.
  The fixture guard is a two-rule stand-in shaped like the real one, not a copy of it.

## Tasks

- [x] `tools/export_public_tree.py` — archive export, sourced rule table, goldens flag, manifest, reference scan
- [x] `tests/unit/export_public_tree_selftest.py` — 21 negative arms, fixture repo, no licensed copy
- [x] `tests/unit/checks/export-public-tree.mk` — the check is a fragment, so `run` picks it up with no list edit

Part two:

- [x] `tools/first-commit.sh` / `tools/first_commit.py` — `--mode squash|curated`, dry-run by default, no repo created, no push
- [x] Same three-outcome verification in both modes; archive sha256 scan over all blobs
- [x] Measured both candidates in `$TMPDIR` on `origin/move/public-tree` = `289ddd62`

## Verification

- [x] `make -C tests/unit check-export-public-tree` — 23 arms, 0 failed
- [x] `python3 tools/export_public_tree.py origin/main <out> --rules-ref origin/prototype/2609-guard`
      — exit 1; **42 paths / 5.35 MiB removed**, matching the guard's own header figure;
      **1651 files / 36.96 MiB** in the tree; **0 findings**; **1 broken link**
      (`README.md:8` embeds `docs/images/ingame.png`)
- [x] `--drop-goldens` on the same ref — the 68 frames (18.41 MiB) leave and
      `tests/integration/golden/{README.md,golden.json,compare_frames.py,check_distinct.py}` stay
- [x] `make EBOOT.PBP -n` in the exported tree — **fails**: `No rule to make target
      'assets/ICON0.PNG', needed by 'EBOOT.PBP'`; `Makefile:542-543` still names the two
      press-kit images the export removes
- [x] `python3 scripts/check-asset-pipeline.py` in the exported tree — **FAIL, 21 findings**
      (19 of 37 manifest `src`s absent); `make check-textures` by contrast names
      `make assets-from-game`, which is #2616's intended behaviour
- [x] `bash scripts/check-chg-record.sh` — the record and its row are read back by the gate
- [x] `python3 scripts/check-doc-index.py` — exit 0
- [x] No PR: the tool serves a ticket that is still blocked (#2613 is blocked by #2622, #2618,
      #2615, #2608, #2607), so it lands on a branch and is reported on the issue

Part two, on `origin/move/public-tree` = `289ddd62`:

- [x] squash `--apply` → exit 0, 1 commit, 1,694 files, `.git` 8.10 MiB (pack 7.83 MiB)
- [x] curated `--apply` → exit 0, 4,026 commits, 1,694 files, `.git` 33.50 MiB (pack 33.00 MiB)
- [x] both tip trees are `0e954fd4…`, identical to the source ref's tree
- [x] curated: 782 excluded blobs known, 0 survive; 2 archive sha256s absent; ticket log pathspec 0 commits
- [x] `--drop-goldens` (secondary): squash 1,626 files / 5.01 MiB, curated 4,025 commits / 15.80 MiB
- [x] dry-run writes nothing; `--out` inside the source repo exits 2

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- **What the export cannot decide for itself.** #2617 (goldens, 18.41 MiB of the 23.76 MiB
  at stake) is a flag because the decision is not the export's: three pooled checks read the
  record, `check-golden-fixtures` exits 1 without it, and `golden-*` / `landing-gate` go with
  it. Until that ticket closes, "the public tree" has two answers that differ by 18 MiB, and
  the tool refuses to pick.
- **The flip re-creates #1858.** `PSP_EBOOT_ICON`/`PSP_EBOOT_PIC1` point at the two
  press-kit images; them being absent is what CHG-1858 fixed by moving them under `assets/`.
  The public tree needs them set to `NULL` (which `build.mak` and `EBOOT_MEDIA` already
  handle) or the EBOOT target fails on every clean clone — including #2610's planned CI lane.
- **A text scan is a net, not a proof.** 344 live mentions remain, dominated by
  `docs/texture-mapping.md` (95 lines) and `src/draw_core.c` (55 lines, many of them cell-size
  comments). The scan cannot tell a comment from a live path; the split it does make — live
  document / history / code-and-build — is the one that decides who has to act.
- The manifest reports `git archive`'s `export-ignore` honours if the ref ever carries any;
  this ref carries none, so the drop set is exactly the rules plus `--drop-goldens`.

## Landing note (2026-12-02, #2606)

The `--rules-ref` window this record describes is closed: the guard and the tool land
together on `move/public-tree` (#2606), so the export sources its rules from the same ref it
exports. The flag stays for measuring an older ref against a newer table, but it is no longer
needed to run the tool. Because the table is parsed rather than restated, #2633's save-state
rule reached the export without an edit to the tool.

## Part two — the first commit itself (2026-12-02)

`tools/first-commit.sh` builds one of the two candidates #2613 is choosing between, in a
directory the caller names. Dry-run by default; `--apply` writes a local repository. It
creates no GitHub repository and pushes nothing.

- **`--mode squash`** — `git archive <ref>` into `--out`, `git add -A -f` (the `-f` matters:
  the exported tree carries a `.gitignore` that names three tracked files, and a plain
  `git add -A` silently dropped `daily/2026-09-20.md`, `scripts/bake_frames.c` and
  `tests/unit/test_issue_lease.sh`), one root commit. The commit takes the source commit's
  author and date, so rebuilding is reproducible.
- **`--mode curated`** — fetch the ref into a fresh repository, then `git filter-repo
  --invert-paths --paths-from-file` over its history. The drop list is every path that ever
  existed, classified by the guard's table plus a documented history-only table (the
  extracted game under `game_love/`, `game_unpacked/`, `Balatro_V011_extracted/`, the
  `.love`/`.vpk` archives, compiled binaries, retired art and capture directories). Commits
  that become empty are pruned by filter-repo and counted.

Both modes run the same verification: the tree against `git ls-files`; every historical
path against the rule tables; every blob id the source table refused, checked for survival
under any name; the game archives' sha256 against every blob in `--batch-all-objects`; and
the ticket's literal `git log --all -- …` pathspec.

**The first curated run failed the ticket's own check.** `game_unpacked/` survived because
`git rev-list --objects` prints one path per object, and the same bytes were first seen as
`game_love/back.lua`. The tool now reads the path universe from `git log --raw -m` (every
name a blob ever had), which is what makes the check able to fail. The `.gitignore` omission
above was caught the same way, by comparing the tip tree to `git ls-tree`.

### Measured, `origin/move/public-tree` = `289ddd62`

| | squash | curated |
|---|---:|---:|
| commits | 1 | 4,026 (27 pruned from 4,053) |
| tracked files | 1,694 | 1,694 |
| tree object | `0e954fd4…` | `0e954fd4…` (identical) |
| `.git` on disk | **8.10 MiB** | **33.50 MiB** |
| `size-pack` | 7.83 MiB | 33.00 MiB |
| blobs / content | 1,683 / 32.29 MiB | 13,814 / 434.77 MiB |
| excluded paths in source | 1,617 / 667.88 MiB | same |
| excluded blobs surviving | 0 | 0 |
| archive sha256 present | 0 of 2 | 0 of 2 |
| ticket log pathspec | 0 commits | 0 commits |

`--drop-goldens` (#2617's decision, off by default) moves squash to **1,626 files / 5.01 MiB
`.git`** and curated to **4,025 commits / 15.80 MiB `.git`**. The 68 frames' re-recorded
history is 131.70 MiB of blob content; curated carries that, squash carries only the 18.48 MiB
tip. That is the largest single cost of curated once the game-derived set is gone.

### Verification output (curated)

```
  tree paths          1694 tracked, 0 refused
  object graph        31299 object(s), 2639 distinct historical path(s), 0 refused
  excluded blobs      782 known from source, 0 survive, 35 shared with a permitted path
  archive sha256      2 archive(s) known, 0 present among 13814 blobs
    sha256 8dc1b97f3d483021a9558a3f0e0679990bba427319ff473dd20ed63ee7d899a1  absent
    sha256 0e3ad060172c2d44b9af3e222e5994c6476abfe709c63674a6ca8ecf829bc852  absent
  log pathspec        0 commit(s) for 'Balatro V0.11/game.love' 'game_unpacked/*' '*.love' 'assets/originals/atlases/*'
  log game_love       0 commit(s)
```

The 35 shared blobs are bytes that also reach a permitted path (the old `assets/settings.ini`
versions are the bulk); none is reachable only through an excluded path. The largest blob
surviving anywhere in curated history is `tests/sidebar_data.h` at 0.69 MiB — there is no
multi-megabyte game art left, which was the failure mode to test for.

### Reading

Squash is the recommendation. It is 4× smaller on disk, has no rewrite to trust, loses 4,052
commits of provenance, and its tree is byte-identical to curated's, so the published code and
docs are the same either way. Curated's only advantages are the commit messages and blame;
its cost is 25.40 MiB of `.git` and a filter-repo invocation whose correctness is a property
of this tool, not of the repository's construction. The 131.70 MiB of superseded golden
frames argues the same way: if #2617 lands "drop the record", curated must be filtered again.

## See Also

- [[docs/ASSETS|Asset Pipeline]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
