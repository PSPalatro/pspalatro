---
type: doc
status: done
area: project
tags: [assets, docs, release]
---

# CHG-2606-public-tree-move

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-02 |
| Last updated | 2026-12-02 |
| Owner | build agent |

## Context

Everything the public flip needs had been decided on the map (#2606) and its tickets, and
none of it had been executed. The tree still tracked 42 game-derived image paths (5.35 MiB:
16 atlas tiles, 19 resampled textures, the four press-kit EBOOT images, three gameplay
screenshots) plus a 4.91 MiB PPSSPP save state that #2633 classified as derived; the docs
still described them as committed; and `README.md` still embedded a screenshot and claimed a
CI badge for a workflow that does not run.

This is the move itself: one branch on which the exclusion, the guard that keeps it from
coming back, the document fixes the removal falsifies, and the landing README all land
together. `main` never carries a planned red — the guard starts refusing on the same commit
that gives it nothing to refuse.

**Not merged here.** The branch waits on the counsel gate (#2618). Nothing is claimed.

## Approach

- **The exclusion is `git rm --cached`, not `git rm`.** 43 paths leave the index and stay on
  disk, so the build, `make check-assets`, the golden harness and `edit-gate` keep working in
  this worktree and every existing clone. 42 are #2609's four image groups; the 43rd is
  `tests/integration/save_states/states/PSPALATRO_menu.ppst` (#2633).
- **The ignore list is atomic with the removal.** `.gitignore` gains
  `/assets/originals/atlases/`, `/assets/originals/textures/`,
  `/assets/{PIC1,ICON0}_converted.png`, `/docs/images/*.png` and
  `/tests/integration/save_states/states/`. Without it, `make assets-from-game` leaves 20
  untracked PNGs and the next `git add -A` re-commits the art the guard exists to refuse.
  The two dead unanchored `ICON0.PNG`/`PIC1.PNG` lines are anchored at `/assets/`.
- **The guard merges with the exclusion** (`scripts/check-no-game-assets.sh`, its selftest,
  the fast-lane step and merge-gate step 0i), cherry-picked from `prototype/2609-guard`. It is
  a path deny list, fails closed (rc 2) on an unreadable index or a broken rule table, wires
  the fast lane unconditionally and treats `findings` as FAIL at the merge gate. Goldens stay
  deferred to #2617 — the commented arm and its 5b assertion are unchanged.
- **The save-state rule is one more `classify()` arm** — `/tests/integration/save_states/states/`
  — because every file in that directory is a capture. Selftest case 5c asserts both
  directions: the `.ppst` is refused, and the harness files beside it (README, scripts, QA
  scripts) are not.
- **`tools/export_public_tree.py` needed no rule of its own.** It parses `classify()` out of
  the guard, so the save-state arm arrived with the guard; the tool's docstring now says so.
  The tool is cherry-picked from `tools/2613-export` — it is how this branch is proven.
- **Docs: every live line the removal falsifies.** The checklist from
  `research/post-exclusion-docs` is the edit list: `README.md`, `CONTRIBUTING.md`,
  `.gitignore`, `docs/ASSETS.md`, `docs/texture-mapping.md`,
  `docs/project/WORKFLOWS.md`, `docs/project/RUNTIME_PNG_RELOAD.md`,
  `.maestro/playbooks/asset-pipeline.md`, `docs/design/menu-revamp-spec.md`, plus the four
  save-state lines the checklist held for #2633 (now decided). `docs/changes/`,
  `docs/archive/` and `docs/audit/` are untouched: naming a removed file is what a record is
  for.
- **README becomes variant B** (#2612): status-led, ASCII, negatives inline. Every number in
  the table now carries the command that produces it. The "1,884 PASS lines" figure is gone
  rather than corrected — a run of `make -C tests/unit run` gives 138 suite headers, 778
  `PASS:` lines and 145 bare `PASS`, so the page says the suite passes, with the command,
  and no count. The CI badge is replaced with a sentence naming #2610.

## Tasks

- [x] `git rm --cached` the 42 image paths and the save state; files stay on disk
- [x] `.gitignore`: five exclusion blocks + anchored press-kit lines
- [x] guard: cherry-pick `prototype/2609-guard` (check, selftest, `verdict.sh` rows, Makefile target)
- [x] guard: save-state arm + selftest case 5c (refused / harness not refused)
- [x] fast lane: hard, unconditional `--staged` step
- [x] merge gate: step 0i, `findings` is FAIL
- [x] export tool: cherry-pick `tools/2613-export`; docstring records the save-state rule
- [x] doc gate: `ABSENT` entries for the three directories and the two press-kit files
- [x] `check-context.sh`: `generat`/`not committed` in `RETIRE_CUE`, matching `check-doc-index`'s cue vocabulary
- [x] all nine checklist files edited; save-state READMEs updated for #2633
- [x] `README.md` swapped for variant B, commands beside every number
- [x] proof: export reports zero findings and zero broken links; both doc gates pass **on the exported tree**
- [x] `verify-assets`: the art-dependent parts defer with a named reason, the art-independent parts
      still run, and the target's third state is could-not-audit (not a pass, not a finding)

## Verification

- [x] `python3 tools/export_public_tree.py HEAD <tmp>` → exit 0, 1,689 files, 32.26 MiB
      (the byte figure moves by a few hundred whenever these records are edited — they are
      in the tree), `findings none`, `references to removed paths — 0 line(s) in 0 document(s)`
- [x] `python3 scripts/check-doc-index.py --root <export>` → exit 0, 149 documents
- [x] `bash <export>/scripts/check-context.sh` → exit 0, all references valid
- [x] `python3 scripts/check-doc-index.py` → exit 0 (worktree)
- [x] `bash scripts/check-context.sh` → exit 0 (worktree)
- [x] `bash scripts/check-assets.sh` → 114 files, 0 violations
- [x] `bash tests/unit/check_no_game_assets_selftest.sh` → exit 0, 35 assertions
- [x] `bash scripts/check-no-game-assets.sh` → exit 0, nothing game-derived tracked
- [x] `make verify-assets` on this worktree (art present) → exit 0, 4 parts pass, reproducibility SKIPPED
- [x] `make verify-assets` **in the exported tree, before** (`289ddd62`) → not a verdict at all: make
      exit 2, 153 lines, eight interleaved 20-file "missing from the game-derived asset set"
      reports, and no part's result anywhere in them
- [x] `make verify-assets` **in the exported tree, after** (`dbadf1c6`, 1,697 files / 32.33 MiB) →
      the could-not-audit state: 3 parts pass (reachability; the UI half of `check-textures`, which
      runs before the deferral; 75 files / 0 PSP-limit violations), 2 not judged for want of the
      art, verdict `exit 3 — could not audit 2 of 5`, remedy named. make's own code is 2 (it
      flattens), its error line reads `[verify-assets] Error 3`
- [x] **the same exported tree with the 20 derived files copied in** → `exit 0`, 4 parts pass + 1
      skipped. So the deferral is not a hiding place: the split is real, and the only difference
      between red-able and not-judged is the art
- [x] **the same exported tree with a 900×900 PNG planted under `assets/`** → `exit 1`, FINDINGS on
      `check-assets` while the other two parts stayed not-judged, i.e. a real defect is not
      absorbed by the third state
- [x] `bash tests/unit/check_verify_assets_selftest.sh` → exit 0, 22 assertions (three states,
      findings beat a deferral, a part that returns 2 *with the art present* is an error rather than
      a deferral, driver/Makefile command parity)
- [x] `python3 tests/unit/check_asset_pipeline_manifest_hint.py` → exit 0 (deferral class, remedy
      text, non-derived miss still a finding)
- [x] `make edit-gate` → PASS on this branch
- [ ] Build passes (`make clean && make`) — not run: no source touched, and the machine was running another gate
- [ ] Tests pass (`make test`) — not run, same reason; the host suite was not re-measured, so README's "the suite passes" is the last recorded `make -C tests/unit run` result rather than a fresh one
- [ ] Visual verification — no UI change

## Context sync

- [x] No — change is internal, no context update needed
- [x] Yes — updated:
  - [x] `docs/project/WORKFLOWS.md` (hot-reload/asset instructions and the docs-images comment)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

The two residuals this branch first left open were closed on it, after review:

- **`make verify-assets` has a third state, and it is not a pass.** The last residual on this
  branch: `verify-assets` was five make prerequisites, so on the public tree the art-reading part
  exploded — make fired a missing-file recipe per absent source at once and printed eight
  interleaved "missing from the game-derived asset set" reports, 153 lines with no verdict and exit
  2 from make itself. The five parts do not share one precondition: `check-textures`' drift half and
  `check-asset-pipeline`'s third guarantee read the art, and the UI-drift half, reachability, the
  limits and reproducibility do not.

  The answer is **could-not-audit**, not green and not red. Green would be the failure this repo
  has already ruled on twice (`check-assets.sh` exits 1 when a file's dimensions cannot be read;
  `build_textures.py --verify` exits 2 for "nothing to verify"). Red would report a defect on a
  tree that is correct as published — and the manifest absence is exactly the shape of the
  `[loads]` false positive this branch already fixed, since every correct public tree has those 19
  entries missing. So a game-derived manifest `src` is now DEFERRED (exit 3, remedy named) rather
  than a finding; a missing `src` that is not game-derived remains a finding.

  `make verify-assets` now composes `scripts/check-verify-assets.sh`, which runs the five checks in
  order and prints one table: `3 of 5 pass · 2 not judged · exit 3`. It does not compose through
  make because make flattens every recipe failure to exit 2 — a drift finding and a could-not-audit
  would be the same number. The `check-textures` split lives in `scripts/check-textures.sh` for the
  same reason. Through make any non-zero arrives as 2; the verdict line, or
  `bash scripts/check-verify-assets.sh`, carries the real code.
- **The doc gate's `ABSENT` is derived, not mirrored.** `check-doc-index.py` reads the guard's
  `classify()` table through `scripts/lib/guard_rules.py` — the same parser
  `tools/export_public_tree.py` uses — and asks it whether a path a live document names is one a
  public tree refuses by design. The six hand-kept entries #2609/#2633 had added are gone, so a
  44th guard rule teaches the doc gate in the same commit; the line must still say *why* the path
  is absent. An `ABSENT` entry the guard already refuses is now itself a finding, so the mirror
  cannot come back one path at a time. A tree whose guard cannot be read is could-not-audit
  (exit 2), never a pass.
- **`[loads]` no longer fails on the tree it ships.** The deploy set is read as the list
  `scripts/deploy-assets.sh` declares: a literal entry is shipped whether or not its bytes are
  here yet, because the derived ones arrive with `make assets-from-game`. `BlindChips.png` and
  `chips.png` — named by `src/`, declared by the list, absent on a clean clone — were reported
  as "shipped by no deploy set", which was false. The check now names them in a note instead,
  and a literal entry absent and *not* game-derived is a new finding, because nothing in the
  tree produces it. Measured on the export: 3 findings -> 1, the remaining one the manifest
  finding #2635 made deliberate (19 of 37 entries are game-derived and absent, naming
  `make assets-from-game`) — closed by the third state below, which reclassifies that one as a
  deferral: the export now reports no findings at all.

Still open, and not this branch's:

- **#2617 (goldens)** and **#2493 (AGENTS slimming)** own their own removals; this branch does
  not pre-empt either. `docs/`'s scrub by #2611 is already on `main` and was not re-run.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
