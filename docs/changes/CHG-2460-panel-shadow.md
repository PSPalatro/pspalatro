---
type: doc
status: done
area: ui
tags: [change, ui, 643, 2460]
---

# CHG-2460-panel-shadow

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

Audit finding **C2** in `docs/audit/COMPONENTS-643.md` (dated 2026-08-06) records
that the standard modal panel is specified with shadow colour `0x90000000`
(`docs/design/component-library.md` §2), but the shared subpage builder left
`shadow_color` at zero, so `ui_draw()` fell back to `0x60000000`. Every subpage
panel was therefore drawn with a shadow 37.5% opaque instead of the specified
56.25%.

The audit's citations have moved since it was written (`ui.c:559-566`), so the
finding was re-verified against the current tree before fixing:

- `src/ui/ui_common.c:90` — `ui_create_subpage_panel()` sets `shadow_offset = 4.0f`
  and `corner_r`, but never `shadow_color`.
- `src/ui/ui.c:929` — the container draw path reads
  `node->shadow_color ? node->shadow_color : 0x60000000`, so a zero field renders
  the weaker shadow.
- `src/ui/ui_cashout.c:85` — the cash-out panel is the only caller that sets
  `shadow_color = 0x90000000` explicitly, which is why it was the one subpage that
  matched the spec.

The finding still reproduces. No consumer of the builder overrides
`shadow_color`; all of them inherited the weaker default.

## Approach

Set the spec value once, in the shared builder, rather than in every caller:

```c
panel->shadow_color = 0x90000000;
```

That is the one place `ui_create_subpage_panel()` creates a node, so every panel
built through it — options, language, profile, challenges, credits, stats, pause,
run info, high scores, and both run-end panels — gets the specified shadow without
per-screen edits. The cash-out panel keeps its explicit `0x90000000`, which now
agrees with the builder instead of being the sole exception.

`ui_draw()`'s `0x60000000` fallback is deliberately left alone: it is the default
for generic containers that ask for a shadow without naming one, not a statement
about the modal panel. `src/ui.h`'s field comment was reworded to say the field's
zero value selects that fallback, so the two defaults cannot be confused again.

## Tasks

- [x] Re-verify finding C2 against the current `ui_create_subpage_panel()` and spec
- [x] Enumerate builder callers and confirm none deliberately overrides `shadow_color`
- [x] Set `panel->shadow_color = 0x90000000` in `src/ui/ui_common.c`
- [x] Clarify the `shadow_color` field comment in `src/ui.h`
- [x] Re-record the goldens for every screen that consumes the builder
- [x] Run the host unit suite and the pre-merge gate

## Verification

- [x] `make EBOOT.PBP RENDER_TEST=1 FRAMEBUFFER_DUMP=1` — exit 0
- [x] `make -C tests/unit run` — exit 0, all suites passed
- [x] `make golden-update GOLDEN_UPDATE_ARGS='--screens "…"'` — exit 0; 11 screens
      recorded, 0 rejected, each verified against a second capture of its own anchor
- [x] `make pre-merge-check` — exit 0

Golden frames were re-recorded for the 11 screens that call the builder. Ten moved;
`challenges` was byte-identical to its previous anchor because its panel is
`SCREEN_WIDTH - 60` × `SCREEN_HEIGHT - 20`, so the 4px-offset shadow falls outside
the frame. Pixel counts below compare the new anchor with the committed one:

| Screen | Slot | Changed px | Screen | Slot | Changed px |
|--------|:----:|-----------:|--------|:----:|-----------:|
| pause | 13 | 1,894 | credits | 10 | 2,292 |
| stats | 19 | 972 | runinfo | 8 | 2,739 |
| options | 25 | 1,931 | language | 26 | 1,736 |
| profile | 24 | 1,868 | high_scores | 27 | 4 |
| won_end | 15 | 1,068 | lost_end | 16 | 2,296 |
| challenges | 23 | 0 (identical) | | | |

The changed pixels are predominantly darker (shadow darkening plus a few
anti-aliased corner pixels), except on `runinfo`, whose frame also carries
unrelated drift because its previous anchor was build `v0.14.2-1404-g23c69ea6`;
see below.

## What I did not establish

- **The pixel counts are not a pure shadow measurement.** Several previous anchors
  were recorded on older builds (credits/options/profile/language/stats at
  `v0.14.2-1738-g8b357e53`, runinfo older still), so their deltas include whatever
  landed between the anchor and `github/main`. The shadow change is the only UI
  change on this branch, and every re-record was verified against its own second
  capture, but the delta was not decomposed per cause.
- **No real-hardware confirmation.** All captures are headless PPSSPP with the
  software renderer. The darkening is visible in the frames (up to 34 RGB levels
  on several screens); it was not checked on a PSP LCD.
- **Why `high_scores` moved by only 4 px.** Geometry suggests the panel nearly fills
  the frame and clips its shadow, but that was inferred from the diff bounding box
  (top-right corner) rather than measured against the layout.
- **Hand-built modal panels were not touched.** The collection category/list/detail
  overlays build their own `ui_vbox` panels with `shadow_offset` and no
  `shadow_color`, so they still take the `0x60000000` fallback. C2 is scoped to
  `ui_create_subpage_panel()`; changing those three is a separate decision.
- **No perceptual palatability check** of `0x90000000` against other overlays; the
  value is taken from the component library as canonical.

## Context sync

- [x] No — change is internal to the UI node builder; no file ownership, key path,
      or architecture document changed. `bash scripts/check-context.sh` passes.

## Notes

- One default in one place: the builder now owns the modal shadow colour. Callers
  that want a different shadow still set `shadow_color` themselves; cash-out already
  sets the same value and needs no edit.
- Goldens that moved: `pause`, `won_end`, `lost_end`, `runinfo`, `credits`, `stats`,
  `profile`, `options`, `language`, `high_scores`. `challenges` did not move and its
  preview/raw were kept unchanged by the update script.
- The preview PNGs for the ten moved screens were regenerated alongside their `.raw`
  anchors; `golden.json` records the new sha256 and anchor commit for each.
- The audit's C2 row now carries a resolved marker, in the same form as C8 (#2454).

## See Also

- [[docs/audit/COMPONENTS-643|Component Library Audit — #643]] — finding C2
- [[docs/design/component-library|Component Library]] §2, standard modal panel
- [[docs/changes/CHG-2454-challenges-rows|CHG-2454]] — the same builder's other
  recent spec correction
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
