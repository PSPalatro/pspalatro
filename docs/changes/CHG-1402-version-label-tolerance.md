---
type: change
status: archived
area: project
tags: [chg, version,label,tolerance]
created: |
---

# CHG-1402-version-label-tolerance

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

#1402 was filed from a claim made while landing CHG-1401, without measuring it:
that the menu and title screen goldens "have been stale since the build-number
scheme landed", because the version label is drawn into the frame and the
goldens "compare sha256". The first half is true and the second half is not:

- the label is drawn into the frame — `src/ui/ui_menu.c:185` (top-right, 0.5x)
  and `src/draw_ui.c:756` (splash, bottom-centre, centred, 0.8x) — and it is
  `VERSION_SHORT`, which the derived build number now makes commit-specific;
- but `sha256` in `tests/integration/golden/golden.json` is a **provenance
  self-check on the committed `.raw` file** (`golden provenance OK [screen]:
  sha256 … matches golden.json`), not the capture comparison. The capture is
  compared to the golden by **tolerance**: at most 8 per channel on at least
  99.5% of pixels (`TOLERANCE=8`, `TOLERANCE_RATIO=0.005` in
  `tests/integration/ppsspp_headless_smoke.sh`, overridable with
  `--tolerance`/`--tolerance-ratio` and not plumbed through the Makefile's
  `golden-test`).

Measured on the merged tree (`v2496_8aab42f5`, `main`) against goldens recorded
on `v0.14.2-570-g6bd0c898` / `v0.14.2-576-gc18ae419` — a different build, a
different number scheme, and a label two characters longer than today's:

| screen | pixels over tolerance | budget (0.5% of 130,560) | headroom | max channel diff | mean abs diff |
|--------|----------------------|--------------------------|----------|------------------|---------------|
| menu   | 16                   | 652                      | 40x      | 74               | 0.0022        |
| title  | 188                  | 652                      | 3.5x     | 115              | 0.0377        |
| blinds | 0                    | 652                      | exact    | 0                | 0.0           |

`GOLDEN PASS` on all three, rc=0 on both runs. **No golden is stale by this
gate's definition, and a moving number cannot make one.**

The issue's other claim — that the staleness went unnoticed — is true and not a
defect: CI cannot provision `Balatro.exe` (licensed, gitignored), so the golden
step SKIPs there and runs locally or on `workflow_dispatch` only
(`tests/integration/golden/README.md` → CI wiring).

## Approach

- Record the measurement in the gate's own README, as a new section ("The version
  label does not move the goldens"), so the claim cannot be re-derived from the
  code by the next reader the way it was derived by this one.
- Correct every carrier of the wrong claim: `CHG-1369-bump-build-number.md`
  ("the visual gate compares `sha256`"), `CHG-1401-derive-build-number.md`
  (Notes: "compare dumped frames byte-for-byte", "stale since that switch", and
  the recommendation to pin), the INDEX row for 1401, and the `Makefile`
  version-block comment, which told the reader to run `make golden-update` when
  the number moves — advice that would rewrite five committed binaries for
  nothing.
- Correct the rest of CHG-1369 that CHG-1401 superseded: the mechanism question
  it parked is answered (the build number is `git rev-list --count HEAD`), the
  "hash-buried" objection applies to `git describe`'s composite string and not
  to a plain integer, and its pre-commit-hook note is historical.
- **Rejected — pinning the label** in `RENDER_TEST` builds, which is what #1402
  itself recommended. It would replace the golden with a frame that renders text
  no shipping build ever shows (the label's content is part of what the screen
  looks like), and it buys nothing measurable: the gate already absorbs the
  label 3.5x-40x inside budget. The cost is real — five goldens regenerated with
  the licensed runtime that CI cannot provision, plus a render-test-only UI
  string to keep consistent.
- No production code touched: docs, one Makefile comment, and the gate's README.

## Tasks

- [x] measure the gate on a build ~27 commits past the goldens' recording build:
      menu, title, and a label-free control
- [x] golden README section with the numbers, and why no regeneration follows a
      number change
- [x] Makefile version-block comment corrected
- [x] CHG-1401 Notes bullet and INDEX row 1401 corrected
- [x] CHG-1369 corrected: the `sha256` claim inline, plus a dated Notes bullet
      (mechanism answered, hook note historical)
- [x] change record + INDEX row
- [x] gates: `check-chg-record.sh`, `check-context.sh`

## Verification

- `make golden-test GOLDEN_SCREENS=menu:0 GOLDEN_RUNTIME=… GOLDEN_PPSSPP=…` →
  `GOLDEN PASS [menu]`, `pixels_over_tolerance: 16`,
  `pixel_ratio_over_tolerance: 0.000123`, `max_channel_diff_any_pixel: 74`,
  `mean_abs_channel_diff: 0.0022`, `golden provenance OK [menu]`; rc=0.
- `make golden-test GOLDEN_SCREENS="title:4 blinds:1" …` →
  `GOLDEN PASS [title]` (188 / 0.001440 / 115 / 0.0377),
  `GOLDEN PASS [blinds]` (0 / 0.0 / 0 / 0.0 — byte-identical),
  `golden distinctness OK: 2 screens, 2 distinct frames`; rc=0.
- The control is the point: the label-free frame is bit-identical, so the label
  is the whole of the difference on the two screens that carry it, and the worst
  of those sits 3.5x inside the budget.
- Both runs used the only runtime on this machine holding the archive,
  `GOLDEN_RUNTIME=<local>/.config/ppsspp/PSP/GAME/PSPalatro-PSP-latro-1-goldenreadme-1358`,
  with `GOLDEN_PPSSPP=/opt/homebrew/bin/ppsspp` (PPSSPPSDL.app 1.19.3).
- `bash scripts/check-chg-record.sh` → rc=0; `bash scripts/check-context.sh` →
  rc=0; `make test` → "All suites passed".
- Not run: CI. This branch changes docs and one comment, so no runner job
  exercises it, and a topic-branch push starts no workflow.

## Context sync

- [x] No — no file ownership, key path, or architecture change: one Makefile
      comment, the gate's README, and change records.

## Notes

- The measured numbers snapshot one build; the durable part is the budget — 0.5%
  of 130,560 pixels = 652. A change that moves more than the label is exactly
  what this gate exists to catch.
- The label grows a character at five digits (`v2496` → `v10000`, build 10000),
  the same order as the two-character change measured here, which still landed
  3.5x inside budget — so the conclusion holds across that transition too.
- The `title` frame is the worst case because its label is centred at 0.8x, so a
  shorter string shifts both halves of the text rather than one end.
- A golden that renders a label the shipping build no longer shows is the
  pre-existing arrangement, not something this branch introduces: the records
  were captured at `v0.14.2-*` and nothing re-captures them when the number
  moves. Making that exact would mean regenerating on every commit — the churn
  the tolerance exists to avoid.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
