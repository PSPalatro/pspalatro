---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2147-golden-fixture-anchors

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

`tests/unit/check_golden_fixtures.py` exits **1 on `github/main`**, on five
screens, so `make -C tests/unit check-golden-fixtures` is red on the integration
line and every agent hitting it in `pre-merge-check` sees a failure nobody
caused. Reproduced on a clean detached worktree of `github/main` (`38a6c811`),
no agent branch involved: `challenges`, `high_scores`, `options`, `profile`,
`stats`.

All five carried `game_build v0.14.2-1487-g981e58ba` while the commit that last
wrote their bytes was `8821d8e3`.

## Approach

**The checker's own message names the trap, and this is it: the pixels are
correct and the label is stale.** Re-recording would overwrite a good baseline
and destroy the provenance it exists to protect, so the fix is the label.

**Which build actually drew these frames.** Not `981e58ba`, and not by guesswork
either — `8821d8e3` (`test(render-slots): the nine menu sub-pages get slots and
goldens (#2038) (#2102)`) added the `.raw`/`.png` files **and** the `src/main.c`
routing that draws them, in one commit. So the tree at `8821d8e3` both contains
the code that rendered these screens and is the commit that wrote the bytes, and
it is the honest anchor.

Verified rather than asserted:

```
$ git log --oneline --diff-filter=A -- tests/integration/golden/*challenges*
8821d8e3 test(render-slots): the nine menu sub-pages get slots and goldens (#2038) (#2102)

$ git show 8821d8e3 -- src/main.c | grep -c '^+.*MENU_STATS'   # the routing is in that commit
$ git merge-base --is-ancestor 500d1f39 8821d8e3               # the one intervening
500d1f39 IS in 8821d8e3's tree
```

`500d1f39` (`fix(#2059): drop GAME_SUBSTAGE_MENU_RUN_SETUP_START`) is the single
commit between the recorded build and the bytes that touches these screens'
declared `sources` — and it is already inside `8821d8e3`'s tree. So the new
label is not a way of making the check quiet; it is the correct commit.

`git describe --tags --always 8821d8e3` → `v0.14.2-1508-g8821d8e3`, and that is
the string written, in the same `RENDER_TEST=1 FRAMEBUFFER_DUMP=1; GE
block-transfer readback` shape the harness records.

**Only five labels changed, and the four from the same batch were left alone.**
`collection`, `collection_list`, `collection_detail` and `language` carry the
*same* `981e58ba` string and pass, reporting `21 commit(s) behind` with nothing
that draws them having changed in between. That is the honest pass for their
declared `sources` (`draw_ui.c`/`ui_builders.c`/`ui_settings.c`), so re-anchoring
them would claim a provenance stronger than the evidence supports. Left as they
are.

## Tasks

- [x] Reproduce on a clean detached `github/main` worktree: rc=1, five FAILs
- [x] Establish which build drew the frames — `8821d8e3`, by `git log
      --diff-filter=A` and `git show`, not by inference
- [x] Re-anchor the five `game_build` labels; touch no `.raw`/`.png`
- [x] Leave the four passing labels from the same batch alone, with a reason
- [x] Confirm the recorded sha256s still match (no pixel was re-recorded)
- [x] Correct CHG-2038's claim that these labels name the bytes' commit

<!-- The concrete steps, one per line. A record carrying unfilled placeholder
     boxes is scaffold, not a record, and check-chg-record.sh rejects it. -->

## Verification

- [x] Build passes (`make clean && make`) — no C changed; see below
- [x] Tests pass (`make test`)
- [x] Visual verification — **not applicable and deliberately so**: the pixels
      are unchanged, so there is nothing new to look at. Re-recording is what
      would have required a runtime, and is what this change avoids.

### Evidence

| check | result |
|---|---|
| `check_golden_fixtures.py` on clean `github/main` | **rc=1**, 5 FAIL |
| same, after this change | **rc=0**, 0 FAIL, 0 WAIVE |
| `challenges`/`high_scores`/`options`/`profile`/`stats` | `522240 bytes, sha256 matches the record` — all five, unchanged |
| the five labels now read | `game_build 8821d8e3 is 0 commit(s) behind 8821d8e3 — the commit that wrote these bytes` |
| `git diff --stat` | **5 insertions, 5 deletions**, one file |
| `json.load` on the edited file | parses; 20 screens |

The diff is five changed strings in `tests/integration/golden/golden.json`. No
`.raw`, no `.png`, no `sha256`, no other `game_build` was touched — and the
sha256 check passing on all five is the proof that the recorded bytes are still
the ones on disk.

**A note on method.** The first attempt round-tripped the whole file through
`json.dumps(indent=4)` and produced a 21/37-line diff, because the file is not
formatted that way. Reverted, and replaced with a line-targeted replacement keyed
on the `grep -n` line numbers, each asserted to contain the old string before
being rewritten. The 5-line diff is the evidence that the method was right.

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

**CHG-2038 records a claim that was wrong**, and this is the second half of why
the gate caught it. Its "What remains unpinned" section says:

> these nine `game_build` labels are recorded from the commit that produced the
> bytes

They were not — all nine carry `981e58ba`, a build whose tree predates the
`src/main.c` code that draws them. Corrected in place. Worth recording because
the record is the thing a future reader trusts when `git log` on `golden.json`
cannot answer the question, which is the trap #2147's note describes.

**Why this class of defect is easy to miss.** The sha256 check passes
independently of the label, so a wrong label produces a screen that is
byte-identical to its record *and* fails provenance. Only check 8 (#1997) looks
at whether the named build's tree contains the code that drew the frame — which
is precisely the question #2147's own note says `git log` will not answer.

**The trap in the fix, stated so the next person does not fall in it:** making
the gate green by re-recording is available without a runtime to a careless
editor, and it is the wrong move here. `8821d8e3` is on this branch's history and
is provably the build that drew these bytes, so no runtime was needed to justify
it — and none was used.

**Unverified:** the frames were not re-captured and no PPSSPP run was performed.
The claim being made is about provenance metadata, and it rests entirely on git
history, which is checkable without a runtime and was checked.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
