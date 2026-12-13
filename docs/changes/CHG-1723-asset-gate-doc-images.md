---
type: change
status: active
area: project
tags: [chg, docs, assets, gate, pre-merge-check]
created: 2026-09-21
---

# CHG-1723-asset-gate-doc-images

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

`make pre-merge-check` was red on clean `github/main` at step 0d, in every checkout, twice — and the
two failures came from one commit, `2ee3f2ac` ("chore: move doc images to assets/ to reduce docs
bloat", landed 2026-09-21 00:33, reachable from `github/main`). Found while running the #1676 lane
gate; not caused by it.

```
Step 0d: Asset pipeline gates (drift/orphans + reachability + PSP limits)
Asset check: 111 files, 3 violation(s)
  [texture_size] assets/ingame.png — 1818x816 exceeds 512x512 max (PSP GE hardware limit)
  [texture_size] assets/shop.png — 1818x810 exceeds 512x512 max (PSP GE hardware limit)
  [texture_size] assets/substage.png — 1822x814 exceeds 512x512 max (PSP GE hardware limit)
  ❌ FAIL: check-assets.sh — PSP asset constraint violation

❌ FAIL: 2 asset-pipeline finding(s)
   [drift] check raised FileNotFoundError: [Errno 2] No such file or directory: '.../docs/texture_pipeline.md'
   [docs] docs/texture_pipeline.md is missing — the pipeline has no document of record
❌ FAIL: check-asset-pipeline — a texture source, output or shipped name is unaccounted for (GH #1328)
```

Two separate mistakes in one commit:

1. **`docs/{ingame,shop,substage}.png` → `assets/`.** `assets/` is the directory
   `scripts/check-assets.sh` owns: it walks it recursively and holds *every* image it finds to the
   PSP GE hardware limit (`MAX_TEX=512`, the real 8888/4444 limit). The three files are
   full-resolution gameplay captures embedded by documentation — 1818–1822 px wide, nothing loads
   them as textures, and no allow-list existed for them. The rule is right; the location was wrong.
2. **`docs/texture_pipeline.md` deleted as bloat.** That path is `DOC` in
   `scripts/check-asset-pipeline.py` — the "document of record" the checker asserts against, and the
   file `check_drift_reporting()` reads. It is also a byte-identical duplicate of
   `docs/archive/texture_pipeline.md`, which is marked **Superseded** and points readers at
   `docs/ASSETS.md`; `docs/ASSETS.md`, `docs/project/CONTEXT.md` and `docs/README.md` all already
   treat `docs/ASSETS.md` as the canonical, live pipeline page. So the *deletion* was defensible and
   only the checker's pointer was left dangling — the same commit that exposed one gate failure
   created the other.

`git status` is clean for `assets/` and `docs/` in a fresh worktree: this is the committed state.

## Approach

Two halves, one record.

**The captures move to `docs/images/`.** Three files, `git mv`, plus the root `README.md` link (the
only reference to any of them). Why that directory:

- outside `assets/`, so the PSP limit no longer applies to images nothing binds as a texture — the
  rule stays exactly as strict for everything it was written for;
- inside `docs/`, where the documents that embed them live;
- free for the corpus gate, which walks `docs/**/*.md` only (`check-doc-index.py`), so a directory of
  PNGs adds no document, no marker and no INDEX row;
- the 3.7 MB that `2ee3f2ac` moved *out* of `docs/` comes back in — the alternative (leaving orphans
  in `assets/` or shrinking the captures to 512×512, which would change every embedding document)
  was not taken, and the reason `2ee3f2ac` gave was bloat, not a rule.

`docs/ASSETS.md` gains a row for `docs/images/` in its directory map plus one paragraph saying why
that directory is the only place a full-resolution image may live. `docs/project/WORKFLOWS.md`'s asset
section says the same next to `check-assets.sh`, so the next screenshot does not re-break the gate.

**The checker points at the page that replaced the deleted doc.** `DOC` in
`scripts/check-asset-pipeline.py` is now `docs/ASSETS.md`, and the failure line prints whatever `DOC`
holds instead of a hard-coded filename, so the pointer cannot drift again silently. `docs/ASSETS.md`
now carries what the checker requires of it — the `sidebar_bg` exception, named in both the prose and
the path form it ships under, and the `tools/check_ui_asset_drift.py` comparator — plus a
`### The six guarantees the pipeline checker asserts` section that lists all six assertions (the page
previously documented four of the five other gates and neither of these two) and a line stating that
the page *is* the checker's document of record, so the next editor knows that sentence is
load-bearing.

Alternatives considered and rejected:

- **Restore `docs/texture_pipeline.md` from `2ee3f2ac^`.** Zero code change and it makes the checker
  green — but it reinstates a second copy of a document whose own banner says it is superseded and
  historical, as the *document of record*, and it needs a new `docs/README.md` row (the existing
  `texture_pipeline.md` row links `archive/`, which is what `check-doc-index.py` counts). A gate
  pointing a reader at history is the defect `check-doc-index.py` was written to stop.
- **Allow-list the three files in `check-assets.sh`.** Cheapest, and it weakens a real hardware rule
  for images that were simply in the wrong directory: the next `assets/*.png` screenshot would be
  added under the same exemption. Exemptions in this script are for PSP-legal art with an unusual
  shape, not for art that never reaches the GPU.
- **Shrink the three captures to ≤512×512.** Changes every document that embeds them and throws away
  the resolution that makes a reference screenshot worth looking at.

## Tasks

- [x] File the issue (#1723) and claim the lease (`scripts/issue-lease.sh claim 1723 hermes-1723` → OK)
- [x] `git mv assets/{ingame,shop,substage}.png docs/images/` + root `README.md` link
- [x] `check-asset-pipeline.py`: `DOC` → `docs/ASSETS.md` (constant, docstring, failure line)
- [x] `docs/ASSETS.md`: directory-map row, the six guarantees, the exception, the drift comparator
- [x] `docs/project/WORKFLOWS.md`: where documentation images live
- [x] Drive both halves' assertions to failure by hand (teeth) and restore the tree
- [x] Change record + `docs/changes/INDEX.md` row
- [x] Re-run step 0b/0d on the merged tree

## Verification

Every number below is from this worktree on top of `github/main` (`289eba6a`), the tree the merge
lands. No `src/` file, Makefile target, manifest entry or texture carray is touched, so
`check-textures` (drift + orphan carrays), `check-reachability` and the UI-asset pixel comparison
(20/20) are unaffected by construction — they were re-run, not re-derived.

- **Before** (this tree, staged change reverted to `github/main`): `bash scripts/check-assets.sh` →
  `Asset check: 111 files, 3 violation(s)` (the three above), rc 1; `python3
  scripts/check-asset-pipeline.py` → `❌ FAIL: 2 asset-pipeline finding(s)` (`[drift]` crash +
  `[docs]` missing), rc 1.
- **After**: `bash scripts/check-assets.sh` → `Asset check: 108 files, 0 violation(s)`, rc 0 (108 =
  111 − the three moved out of the scanned tree). `python3 scripts/check-asset-pipeline.py` → all
  seven sections green, `docs/ASSETS.md: 1/1 exceptions documented`, rc 0.
- **The rest of step 0b/0d**: `bash scripts/check-context.sh` → rc 0 (all four checks ✅, so the root
  `README.md` link and the new `docs/images/` references resolve);
  `python3 tools/check_asset_reachability.py` → `OK: all 36 manifest entries reachable`, rc 0;
  `python3 scripts/check-doc-index.py` → `docs corpus ok: 118 document(s) reachable from
  docs/README.md, all marked, every link resolves, every backticked repo path resolves`, rc 0.
- **Teeth, image half** (the mutation is the *reverse* of the fix): copy one moved capture back to
  `assets/` → `Asset check: 109 files, 1 violation(s)` / `[texture_size] assets/zz-probe-shop.png —
  1818x810 exceeds 512x512 max (PSP GE hardware limit)`, rc 1; remove it → `108 files, 0
  violation(s)`, rc 0. So the gate still catches exactly what it caught on `main`, and the only
  thing that changed is where the files live.
- **Teeth, checker half** — `scripts/check-asset-pipeline.py`'s three document-of-record assertions,
  each driven to failure against the real tree and then restored (original bytes written back from
  memory, never `git checkout --`):
  1. `DOC` → `docs/does-not-exist.md` → `[docs] ... is missing — the pipeline has no document of
     record` + the `[drift]` `FileNotFoundError`, rc 1;
  2. every `sidebar_bg` occurrence removed from `docs/ASSETS.md` → `[docs] docs/ASSETS.md does not
     mention the sidebar_bg exception`, rc 1;
  3. `tools/check_ui_asset_drift.py` removed from `docs/ASSETS.md` → `[drift] docs/ASSETS.md does not
     mention tools/check_ui_asset_drift.py`, rc 1;

  and the unmutated tree back → rc 0. Note (2) needed *every* occurrence gone: the mention rule is a
  substring test, so the shipped path spelling `…/sidebar/sidebar_bg.png` counts as naming it — the
  same weakness the deleted doc had, left as-is rather than widened in this change.
- **`make pre-merge-check`** in this worktree (one full run, log kept). Every step that runs before the
  build is ✅ PASS: step 0 (`check-chg-record`, `check-conflict-markers`, `check-context`,
  `check-assets`, `check-textures`, `check-reachability`, `check-asset-pipeline`), step 0e
  (`check-disc-id-isolation`, `check-test-reachability`) and step 0h (`check-doc-index`,
  `doc-status --check`). The run then stops at step 1, `make clean && make` →
  `pack-pbp EBOOT.PBP …` / `ERROR: Could not open the file. (ICON0.PNG)` — a fresh worktree has no
  deployed assets, the pre-existing limit every lane records; `pspalatro.elf` links and strips earlier
  in the same log, and no `src/` file is in this diff. The claim made is the steps, not the recipe's
  exit code. Step 0c's unmerged-branches warning (36 branches across the repo's worktrees) is
  pre-existing and advisory.
- **Not run / not claimed**: no golden is affected, so no capture was re-recorded (nothing under
  `src/` changed); `make test`'s host suites are not this change's verdict — this is a docs + script
  change with no C in it — but the doc gates it shares (`check-doc-index.py`, `check-context.sh`,
  `check-chg-record.sh`) were run directly and are green.

## Context sync

- [x] Yes — updated:
  - [x] `docs/ASSETS.md` (directory map, the six pipeline guarantees, the drift comparator, the
    document-of-record note)
  - [x] `docs/project/WORKFLOWS.md` (where documentation screenshots live; the gate list completed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- **`shop.png` and `substage.png` are unreferenced captures.** Only `ingame.png` is embedded
  (root `README.md`); the other two are named by no doc, script or build file, which is the state
  `9f41e4b0` ("remove orphaned docs screenshots", 2026-09-07) already retired them for. They are kept
  and relocated rather than deleted: deleting user-visible reference art is a different decision from
  unredding a gate, and it is the author's to make. If the reference corpus does not want them, a
  follow-up can drop them — the move is a precondition of that either way.
- The pipeline's *guarantees* used to be documented in a superseded page. Worth knowing before
  touching `DOC` again: `check-asset-pipeline.py` asserts *claims stated in a document*, not the
  document's existence, so repointing it is only honest when the new page actually states them —
  which is why the two sentences it reads are now also the two sentences `docs/ASSETS.md` is
  arranged to keep.
- Retired-name discipline: `docs/texture_pipeline.md` is a name a dated record may still cite
  (`docs/changes/`, `docs/audit/`, `docs/pipeline/` are exempt), but no live page points at it any
  more; `docs/ASSETS.md` and `docs/project/CONTEXT.md` point at the archived copy and say why.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
