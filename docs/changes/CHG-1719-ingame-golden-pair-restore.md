---
type: change
status: active
area: project
tags: [chg, goldens, tests, merge-resolution]
created: 2026-09-21
---

# CHG-1719-ingame-golden-pair-restore

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

`make test` — the repo's own stated gate — was red on clean `github/main` (289eba6a) at
`check-golden-fixtures` (`tests/unit/Makefile:809`), and only there:

```
  FAIL ingame: sha256 aa2903307669… does not match the record's 56a4b0347264… — the pair was
  committed inconsistently; re-capture with `make golden-update` rather than editing either half
```

`run:` lists that check as a prerequisite (`tests/unit/Makefile:822`), so the failure aborted the
target **before the suite loop** — `make test` printed the checks and never "All suites passed", so
none of the 83 host suites was judged by it. The red outlived several landings because it reads like
a unit failure and is not one.

The frame is real and current; the ledger line was the stale half:

- `tests/integration/golden/ingame_frame_120.raw` hashes to `aa29033076698503…` at HEAD and at
  `github/main`.
- `golden.json`'s `screens.ingame.sha256` named `56a4b03472646847…` with
  `game_build "v0.14.2-1070-g625e0d2d"`.

Forensics, from `git log -p -- tests/integration/golden/golden.json`:

- `a7fee0fe` (`fix(ui): deck count sits above the pile… #1675`) is the commit that intentionally
  moved this frame. It wrote **both** halves together — the `.raw` and `.png` above, and the record
  `aa290330… / v0.14.2-1120-ga01993ff`. Its own parent
  (`git show a7fee0fe^:tests/integration/golden/golden.json`) carries exactly the pair now in the
  tree, and that revision's `.raw` blob hashes to exactly `56a4b034…`: the clobbered values are the
  *pre-#1675* record, not some other frame's.
- `52b256f5` (the merge of PR #1709) resolved `golden.json` to the newer side; `git show
  f18f8788:tests/integration/golden/golden.json` shows mainline carrying `aa290330…` after that
  merge.
- `d069af97` (`fix(shop): widen action button column to fit 'Next Round' text`) then reverted the
  `ingame` record to that pre-#1675 pair while leaving the `.raw` at `a7fee0fe`'s. Its author date
  is 10:05 but its commit date is 10:47 and its parent is `f18f8788` (the 10:30 merge): a commit
  authored on an older base, committed onto the merge afterwards, whose `golden.json` hunk (it also
  re-recorded `shop` against build `v0.14.2-1051-g1153c1d2`, its old base) carried the older
  `ingame` pair in with it.
- A runtime-free audit of the 30 commits that touch `golden.json`, oldest first — for each commit
  compare the recorded `sha256` with the sha256 of the `.raw` blob in that same tree, and flag every
  transition where exactly one of the two moved — finds **exactly one** such split: `d069af97`,
  `ingame`. The `shop` half `d069af97` also rewrote is self-consistent (its `d0ca6630…` record
  matches the committed `shop` `.raw`), so no other screen was reverted the same way.

The damage went beyond the checker: the harness refuses to compare a golden whose provenance is
untrustworthy, and it does so **before booting** (`tests/integration/golden/README.md`,
"Regenerating goldens"): `make golden-test GOLDEN_SCREENS="ingame:2"` exited 2 with
`GOLDEN META FAIL … records sha256 56a4b034… for screen 'ingame'` and never started PPSSPP. So
`ingame` had *no* pixel verdict — it failed closed, not merely red.

## Approach

**Restore the record half; do not re-record.** The two halves of a golden pair are written by one
capture, so a disagreement has to be adjudicated by provenance, and here every piece of it points the
same way: the `.raw` in the tree is the newer re-record from the commit that deliberately moved this
frame, the `.png` written by that same capture decodes to the same pixels as that `.raw`, mainline
carried the matching record until `d069af97`, and the value now in the file is byte-identically the
pre-re-record pair. The record line is therefore the half a rebase clobbered, and closing the gap by
restoring `aa290330… / v0.14.2-1120-ga01993ff` puts back what the harness wrote at `a7fee0fe`.

The checker's hint says "re-capture … rather than editing either half"; that is the right default when
a disagreement has no recoverable history, because hand-editing turns an unknown into a guess. It does
not apply to a value recovered verbatim from git (`f18f8788:.../golden.json`), and the capture below
proves the frame it describes is the frame `main` renders.

Rejected alternatives:

- **Re-record `ingame` (option 2 in the card).** It needs a runtime and an anchor worktree, and it
  would rewrite a frame that is already byte-accurate — `scripts/golden-update.sh`'s own rule is that
  a byte-identical frame is not relabelled, precisely so a re-record cannot churn provenance for no
  pixel change. A fresh anchor would also make the ledger read "0 behind" instead of naming the
  commit that moved the frame, i.e. it would delete the evidence that the frame was re-recorded for
  #1675.
- **Delete the pair's `ingame` entry / narrow the gate.** Neither the sweep nor `check_distinct.py`
  would notice, and it would leave the one screen whose frame #1675 moved out of the pixel gate.
- **`make golden-record` / `--update-golden` to re-sync the metadata.** Same rewrite as re-recording,
  but through the raw path that stores an unverified capture (its own comment says prefer
  `golden-update`).

Nothing else is touched: the `.raw`, the `.png` and every other screen's record, tolerance, seed and
sources are unchanged, so the change is two values in one JSON file.

## Tasks

- [x] Reproduce the red on a clean `github/main` worktree (`check-golden-fixtures`, and the
      `golden-test` provenance refusal behind it)
- [x] Adjudicate the two halves from `git log -p` + the pre-clobber record, and audit the whole
      history of `golden.json` for the same class of split on any other screen
- [x] Restore `screens.ingame.sha256` / `game_build` to `a7fee0fe`'s pair
- [x] Capture the frame on this tree to prove the `.raw` is what `main` renders
- [x] Confirm `make test` reaches and passes the suites now that the prerequisite is green
- [x] Change record + INDEX row

## Verification

- **Before** (this worktree with the clobbered record restored from `f18f8788`, nothing else):
  `make -C tests/unit check-golden-fixtures` → rc 2, the `FAIL ingame` line above; and
  `make golden-test GOLDEN_RUNTIME=… GOLDEN_SCREENS="ingame:2"` → rc 2,
  `GOLDEN META FAIL … records sha256 56a4b034726468471fede7639be8983b378aed3da6c3f8a2d91870ffb7a63adf
  for screen 'ingame'` / `HARNESS FAIL: golden provenance inconsistent`, with no PPSSPP boot. That
  pair of failures is the mutant for this change: putting the old values back reproduces both exactly.
- **After** — the pixel verdict that was missing, on the same tree:
  `make golden-test GOLDEN_RUNTIME="$HOME/.config/ppsspp/PSP/GAME/PSPalatro-verify-main"
  GOLDEN_SCREENS="ingame:2"` → `GOLDEN PASS [ingame]: frame matches golden within tolerance`, and the
  harness JSON is exact rather than within budget: `pixels_over_tolerance 0` of 130560,
  `pixel_ratio_over_tolerance 0.0`, `max_channel_diff_any_pixel 0`, `mean_abs_channel_diff 0.0`,
  `match true`. The committed `aa290330…` frame is byte-identical to what this tree renders at frame
  120, so the restored record names a frame `main` actually produces.
- **The gate**: `make -C tests/unit check-golden-fixtures` → rc 0 — 10 screens, 10 mutually distinct
  frames, every declared `sources` list valid, every anchor present and on the integration line
  (`ingame: anchor a01993ff … 36 commits behind`, `a01993ff` being `a7fee0fe`'s parent), gate
  parameters and seed matching the harness.
- **`make test` reaches the suites again**: rc 0, `All suites passed` (18,553-line log). 83 suites
  built and run (83 log files under `build/unit-run-logs/`; `check-test-targets` agrees: "83 suites,
  every one wired"), 0 failing, and 0 unwaived `runtime error:` findings across them. This is the
  verdict the red had been masking, reported separately as the card asked.
- **No other screen was reverted the same way**: the 30-commit `golden.json` history audit above
  (record-vs-`.raw` sha per commit) reports exactly one split — `d069af97` / `ingame`. `shop`, the
  other screen that commit touched, is self-consistent.
- **The preview half agrees too**: decoding `ingame_frame_120.png` and comparing it with
  `ingame_frame_120.raw` (RGB, 480x272) gives 0 differing pixels — `a7fee0fe` wrote the raw and the
  preview from one capture, so restoring the record leaves no third half incoherent.
- **Style**: `git clang-format --diff $(git merge-base github/main HEAD) -- tests/integration/golden/golden.json`
  → no change (clang-format 22.1.8, the version CI pins); the edit is inside JSON string values only.
- **Corpus**: `python3 scripts/check-doc-index.py` → rc 0 (118 documents reachable, all marked, every
  link and backticked path resolves).
- Fresh-worktree note, not this change's defect: `make golden-test` in a worktree cut from the remote
  tip first died at `pack-pbp … ERROR: Could not open the file. (ICON0.PNG)`. Root `ICON0.PNG` /
  `PIC1.PNG` are untracked and have no generator — `cp assets/ICON0.PNG assets/PIC1.PNG .` is the
  documented convention (CHG-1680) and was enough.

## Context sync

- [x] No — the change alters no path, ownership or architecture; it repairs one provenance value in a
      committed fixture.

## Notes

- **`ingame` is reported "presumed stale" and is byte-accurate.** `check_golden_fixtures.py`'s
  source-drift report names two commits since the anchor that touch `ingame`'s declared sources —
  `a7fee0fe` itself (the re-record, by construction) and `2833d148` (`feat(deck): show collected tag
  icons above deck pile #1683`, which added the icon loop to `src/draw_gameplay.c`). The capture above
  shows that report is the presumption it is documented to be: the tag loop draws only when
  `g_game_state.tags.tag_count > 0`, and the harness's `RENDER_TEST` ingame boot has collected no
  tags, so the frame is unchanged — 0 pixels over tolerance, 0 maximum channel difference. Recorded
  because the report is what a reviewer will ask about; the honest answer is "re-record changes
  nothing here, so re-recording is not the fix".
- **The stale-preview class is real and separate.** The `.png` is the human-readable half of a
  golden, and two of them no longer match their committed `.raw`: `blinds_frame_120.png` decodes to
  the `blinds` `.raw` as of `269d4a30` (two re-records ago) and `shop_frame_120.png` to the `shop`
  `.raw` as of `32150e5b` (before `d069af97`'s). Nothing checks this — `check_golden_fixtures.py`
  compares the record with the `.raw`, never with the preview — so it is filed as its own card rather
  than folded in here. The `ingame` preview is not affected, which is why it is mentioned rather than
  fixed.
- Two halves of one artifact being written by one capture is what makes this class detectable at all:
  `check-golden-fixtures` exists because a bad merge once resolved `menu_frame_120.raw` from one parent
  and `golden.json` from another (`tests/integration/golden/README.md`), and it caught this recurrence
  runtime-free, on every `make test`, from `d069af97` until now. What it cannot do is adjudicate which
  half is right, which is why this record keeps the git evidence rather than only the verdict.
- The `Makefile`'s `run:` prerequisite list is why this red was so expensive: a failing `check-*`
  target costs the *whole* suite verdict, and `make -j8` stops launching jobs at the first failure, so
  the checks listed after the red one never ran either (`check-golden-json-style`,
  `check-golden-fixtures-selftest`, `check-issue-lease`, `check-import-park`). They all ran and passed
  in the `make test` quoted above.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
