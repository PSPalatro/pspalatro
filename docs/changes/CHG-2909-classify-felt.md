---
type: doc
status: in-progress
area: project
tags: [release,provenance,export]
---

# CHG-2909-classify-felt

Issue: https://github.com/scotthawes/PSP-latro/issues/2909

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

`tools/export_public_tree.py` ended every run with **"not publishable as it stands"** for
one reason only: eight paths under `assets/originals/` that no guard rule refuses and no
verdict names — the felt set (`felt_paint`, `felt_boss`, `felt_pack`, each with a `.t8`)
and the splash backdrop (`splash_square.png`/`.t8`).

They were already ours. The gap was classification, not provenance.

## Approach

Establish the claim by regeneration rather than by assertion, then record it in the two
places that decide:

- **Regeneration.** `tools/gen_felt_texture.py` (default palette) reproduces
  `felt_paint.png` **pixel-identically**, and its `.t8` **byte-identically**.
  `tools/gen_splash_texture.py --square` does the same for `splash_square`. The `.png`
  bytes differ only because PIL's encoder changed; the pixels do not, and the `.t8`
  tiles — what actually ships — are exact.
- **`felt_boss` / `felt_pack`** are the same tool under different palettes, from
  `72e05c85` (#2817): navy BOSS_TUNE and the hue-rotated red stops.

Then the verdicts: `KNOWN` in `tools/export_public_tree.py` gains six entries (one per
path, each citing CHG-2688 or `72e05c85`), and `PROVENANCE.md` gains two rows — the
published half of the same claim.

## Tasks

- `tools/export_public_tree.py`: six `KNOWN` entries, status `OURS`.
- `PROVENANCE.md`: a felt row and a splash row under "In the tree".
- Regeneration evidence recorded in both, so a reader can re-run the tools and check.

## Verification

- [x] `tools/export_public_tree.py` on this branch: **`findings none — every path under a
      guarded directory is classified`**, verdict `ok`.
- [x] `tests/unit/export_public_tree_selftest.py`: 29 passed, 0 failed.
- [x] Regeneration: `.t8` byte-identical for `felt_paint` and `splash_square`; PNG pixels
      identical for both.
- [x] Build passes (`make edit-gate` — build ok)
- [ ] Visual verification — N/A, no rendered surface changed

## Context sync

- [x] No — change is internal, no context update needed

## Notes

The `KNOWN` table lives in the exporter, not in the guard: the guard refuses by rule,
while this table carries the verdict for paths a rule deliberately lets through. That
separation is why the guard's verdict did not change here — it was already clean — and
why the export's did.

## See Also

- [[docs/project/flip-runbook|The flip runbook]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
