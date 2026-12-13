---
type: change
status: archived
area: ui
tags: [chg, ui,asset,drift]
created: |
---

# CHG-1428-ui-asset-drift

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

#1328 put the UI generator into the build graph and recorded the trade-off it was
leaving open: *"the committed UI PNGs do not reproduce byte-for-byte under the
current Pillow (pixels identical, encoder bytes differ across all 20 files). The
gate therefore compares names and sets, not bytes."* That deferral had a
consequence nothing measured. The prerequisite it chose — `$(UI_GEN_OUT):
tools/generate_ui_assets.py` — means a *newer generator* rewrites all 20 tracked
PNGs as a side effect of every target that depends on them: the manifest rule,
`deploy-assets`, and `check-textures`, which is the target the pre-merge gate runs
as step 0d. A gate run could therefore leave 20 modified PNGs in the tree with no
pixel changed.

Reproduced on `main` (`ddc5513b`) before this change:

```
touch tools/generate_ui_assets.py && make check-textures
git status --porcelain -- assets | wc -l   →  20
```

The generator ran 9 times in that run. Independent confirmation: a sibling
worktree at the same commit (`psp-latro-1-1332-control`, detached, 0 commits
ahead) had 15 of the same PNGs modified from its own build. A bare `make` or
`check-textures` on a warm tree does **not** trigger it — four fresh probe
worktrees at one commit split 1 dirty / 3 clean — which is why it presented as
intermittent.

No check could report it, which is the part that made it a defect rather than
noise:

- `scripts/check-asset-pipeline.py`'s generator check asks that each declared
  output **exists** (a name/set comparison, as CHG-1328 says).
- `check-textures` compares carrays that were generated *from* those same PNGs,
  so "the carray matches its source PNG" is true by construction.

Measured with a comparator that decodes both sides: all 20 files are
byte-different and pixel-identical (`assets/originals/editions.png` 6524B
committed → 7923B regenerated; `assets/generated/ui/shop_info_118x100.png` 622B
→ 614B). Sweeping the encoder on **all 20 outputs** — `Image.save(
compress_level=0..9, optimize=False/True)`, 20 settings per file — reproduces
**0 of 20** committed files (Pillow 12.3.0 / zlib 1.2.12 here; the committed
files came from an older encoder). **The issue's first direction —
"pin the encoder so regeneration is a no-op" — is therefore not available**, and
pinning a parameter set would only have made the tree dirty against a different
Pillow. What is left, and what this change does, is the second: make drift
reportable, and stop the build from rewriting the tree it is auditing.

## Approach

- **The build no longer rewrites tracked assets.** `$(UI_GEN_OUT)` keeps its
  recipe and loses its prerequisite. A target whose recipe has no prerequisites
  still runs when the file is **missing** — #1328's actual requirement, its
  "a file that does not exist cannot appear in that list" problem — while a
  present file is never rewritten implicitly. Measured both ways: `make -n
  assets/generated/ui/sidebar/sidebar_bg.png` → `is up to date`; move the file
  aside → the generator recipe is what make would run.
- **`make regen-ui-assets` (new)** is the deliberate refresh and the only path
  that touches the committed PNGs. `generate-assets` now depends on that phony
  target rather than on `$(UI_GEN_OUT)`, so the explicit command still means
  "regenerate" instead of silently doing nothing when the files are present.
- **`tools/check_ui_asset_drift.py` (new)** regenerates the declared outputs into
  a temp dir and compares them with the committed files by **decoded pixels** —
  mode, dimensions, RGBA bytes, first differing pixel named. Exit codes: 0 clean,
  1 drift, 2 environment (no Pillow, generator broken), 3 selfcheck failed. It
  runs its comparator's selfcheck first — a byte-different/pixel-identical pair
  must pass, a one-pixel edit and a resize must fail — because a comparator that
  cannot fail is the defect this area keeps producing.
- **`--orig-outdir` on the generator** (2 lines + a flag): four of the 20 outputs
  are written to the module-level `ORIG` instead of the `--outdir` they are
  passed, so `--outdir` alone was not a complete redirect and a checker built on
  it would have modified the tree it was auditing. With the flag,
  `--outdir <tmp> --orig-outdir <tmp>` writes nothing into the tree (verified: 0
  modified asset files after a full check). `--list-outputs` still reports the
  committed paths, because the rebind happens after the list branches return.
- **Wiring**: the check is a line in `check-textures`, so
  `scripts/pre-merge-check.sh` step 0d gates it without the gate script being
  touched, and a named target `check-ui-asset-drift` that `deploy-assets` depends
  on, so placeholder art the generator can no longer produce stops a deploy
  instead of being copied. `deploy-assets` keeps `$(UI_GEN_OUT)`, which now only
  fills in a missing file. The check costs ~1s (measured: `real 0m0.988s` for
  all 20 outputs), which is why it can sit on the deploy path as well as in the
  gate.
- **`scripts/check-asset-pipeline.py` gains a seventh check, `drift`** — the
  Makefile rule carries no generator prerequisite, `regen-ui-assets` exists,
  `check_ui_asset_drift` is named in both `check-textures` and `deploy-assets`,
  and `docs/texture_pipeline.md` documents it. Both directions, like its
  neighbours: the fix and its reachability are each asserted, so neither can be
  quietly cut later.

Trade-off recorded: a *stale but present* PNG is no longer rebuilt by an
unrelated target, so `make deploy-assets` no longer refreshes art implicitly —
it fails, through the drift check, and names `make regen-ui-assets`. That is the
intent of #1328's "make deploys fail loudly"; what changed is that the loud
failure now *reports* the drift instead of silently rewriting the files that a
`git status` would then have to explain.

## Tasks

- [x] Reproduce the drift and root-cause it to the `$(UI_GEN_OUT)` prerequisite
- [x] Rule: no generator prerequisite; `regen-ui-assets` as the deliberate path
- [x] `generate-assets` and `deploy-assets` updated to the new contract
- [x] `tools/check_ui_asset_drift.py` — pixel comparison, selfcheck, exit codes
- [x] `--orig-outdir` so the check never writes into the tree
- [x] Wired into `check-textures` (step 0d) and `deploy-assets`
- [x] `scripts/check-asset-pipeline.py` `drift` check + doc updates
- [x] `docs/texture_pipeline.md`: build-graph paragraph, drift section, tool list
- [x] CHG record + INDEX row

## Verification

- [x] Drift check on `main`'s committed assets: `rc=0`, 20/20 outputs
      "byte-different, pixel-identical — encoder, not art" (the CHG-1328
      measurement, now produced by a check instead of by hand)
- [x] Tree untouched by the check: `git status --porcelain -- assets` → 0 lines
- [x] Comparator selfcheck: byte-different/pixel-identical → `OK`, one-pixel edit
      → `PIXELS`, resize → `SIZE`
- [x] The original repro is defused: `touch tools/generate_ui_assets.py && make
      check-textures` → `rc=0`, `git status --porcelain -- assets` → **0** (was 20)
- [x] `make -n` semantics: present output → "is up to date"; missing output → the
      generator recipe is what make runs (#1328's requirement preserved)
- [x] Real drift is reported, precisely: one committed PNG edited (single pixel,
      `sidebar_bg.png`) → `rc=1`, one finding naming exactly that file; restored
      → `rc=0`
- [x] Mutation-tested, each fault injected then reverted, `scripts/check-asset-pipeline.py` re-run green after every revert:

      fault                                          verdict  finding
      generator prerequisite returns to the rule     caught   [drift] Makefile $(UI_GEN_OUT) lists tools/generate_ui_assets.py as a prerequisite — a newer generator then rewrites 20 tracked PNGs as a build side effect (#1428)
      drift check unwired from check-textures        caught   [drift] check-textures does not run tools/check_ui_asset_drift.py — scripts/pre-merge-check.sh step 0d gates check-textures, so pixel drift would merge unreported
      regen-ui-assets target removed                 caught   [drift] the Makefile has no regen-ui-assets target — the one deliberate path that may rewrite the committed PNGs is gone
      deploy-assets loses the drift prerequisite     caught   [drift] deploy-assets does not depend on check-ui-asset-drift — placeholder art the generator can no longer produce could still be shipped
      checker file absent                            caught   [drift] tools/check_ui_asset_drift.py is missing — nothing compares the committed UI PNGs with what the generator produces

- [x] `python3 scripts/check-asset-pipeline.py` → `rc=0` with `[drift] drift: no
      generator prerequisite on the build path, pixels compared, check gated and
      deployed`
- [x] `make verify-assets` → `rc=0` — the drift check above plus
      `Asset check: 99 files, 0 violation(s)`
- [x] `make test` → `rc=0`, `All suites passed`
- [x] `bash scripts/pre-merge-check.sh` → `GATE_RC=0`, *"All pre-merge checks passed — ready to
      merge into main"*, run on the rebased head (`d4aacce7`, after `main` gained #1332) with
      `PSP_LATRO_SKIP_CPPCHECK=1`. This branch touches no C/H file, so cppcheck's verdict over
      `src/` cannot differ from `main`'s and the step costs 20+ minutes; every other step ran
      unskipped. CI on the same head (run `34770204246`) is fully green: PSP Build, Unit Tests
      (Host), Code Style, Semgrep, Asset Constraints.

## Context sync

- [x] Yes — updated:
  - [x] `docs/texture_pipeline.md` (build-graph paragraph, "Drift is compared by
        pixel, not by byte", tool list; `scripts/check-asset-pipeline.py` fails if
        the doc stops naming the checker)
- [ ] `docs/project/CONTEXT.md` — no key file or constraint changed
- [ ] `docs/project/REFERENCES.md` — no skill added or removed
- [ ] `docs/project/WORKFLOWS.md` — no build/test/deploy *command* changed;
      `make regen-ui-assets` is new but additive to the existing
      `make generate-assets`
- [ ] `docs/ARCHITECTURE.md` — no layer changed

## Notes

- The 20 committed PNGs were deliberately **not** re-encoded to match the current
  Pillow. That would rewrite 20 binaries for zero pixel change and drift again at
  the next Pillow, and it would leave the tree dirty for anyone whose encoder
  differs — the exact failure being fixed. A pixel comparison is the only
  comparison that holds across toolchains and still moves with the art.
- `assets/originals/*` are regenerated by `regen-ui-assets`/`generate-assets` too;
  the four generators that ignore `--outdir` now honour `--orig-outdir` when it is
  given. Their default behaviour is unchanged (`--outdir` still does not move
  them), which is what #1328's `--list-outputs` contract depends on.
- Sibling observation from the reproduction, not fixed here: at `ddc5513b` a
  second worktree (`psp-latro-1-1332-control`) carried 15 of the same modified
  PNGs from its own build, so the drift was repo-wide rather than local to one
  checkout.
- The carray comparison in `check-textures` is unchanged and still worth having —
  it catches a manifest that disagrees with the PNGs on disk. It is the *pair*
  that covers both directions: carrays vs PNGs (there) and PNGs vs generator
  (here).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
