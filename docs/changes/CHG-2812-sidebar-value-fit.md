---
type: doc
status: done
area: project
tags: [ui, sidebar]
---

# CHG-2812-sidebar-value-fit

| Field | Value |
|-------|-------|
| Created | 2026-12-10 |
| Last updated | 2026-12-10 |
| Owner | build agent |

## Context

The sidebar's value counters were still fitted with thresholds derived for the
old 6x11 font (5 px/digit). Since the panel's #2528/#2737 rebuild the values
draw in `FONT_ROLE_LARGE` (font_22px, 10 px/digit), so:

- a 5-digit score (50 px) overflowed its 44 px capsule;
- a 4-digit chip total (40 px) overflowed its 37 px pill, and mult likewise;
- `$12345` (59 px) overflowed the 50 px money field;
- the hand line was measured against 116 px while the element table gives it
  88 px, and boss debuff lines (64-72 px) had no fit at all in their 54 px
  column.

Formatting also diverged from the reference. The score used `%g`, so 1,234,567
printed as `1.23457e+06` with no separators; mult used `%.0f`, so a 4.5
multiplier printed as `5`. The reference routes both through `number_format()`
(`functions/misc_functions.lua:983`): comma grouping, fractions below 100 kept,
scientific only at 1e11.

The suite could not see any of this: the value boxes fit their bands, so
`sidebar_overflow()` passed, and `graphics_get_text_advance()` is stubbed to 0
in host tests.

## Approach

- Add `sidebar_format_number()`, a port of the reference's `number_format()`:
  group thousands, keep two decimals below 10 / one below 100 / none above,
  switch to `%.3feN` at 1e11 (rounding through `%.4g` exactly as the reference
  does).
- Use it for score, chips, mult, money (with the `$` prefix), the target score
  and the shop's "to beat" line.
- Replace every length threshold with `sidebar_fit_label()`: measure the
  renderer's own advance against the node's element-table width and step the
  size down in 0.05 to a 0.35 floor. Run it once over every visible label after
  the update walk, so the hand line and boss debuff rows are covered by the
  same rule.
- Return the target-score helpers as `double` instead of casting to `int`, so a
  late-endless target cannot overflow before it is formatted.
- The host suite gets opt-in font metrics (roles resolve to distinct slots and
  a small advance table), so the fit is asserted rather than assumed. The shared
  zero stub still applies to the rest of the suite.

## Tasks

- [x] Add the reference number formatter and route every counter through it.
- [x] Add the measured fit and apply it to every visible label.
- [x] Make the hand/debuff every-label rule replace the stale 116 px check.
- [x] Add `test_counter_values_format_and_fit` (grouping, fractions, 1e11
      switch, and fit for score/chips/mult/money/hand/debuff).
- [x] Mutation-check the fit: disabling it fails at `score->text_size < 1.0`.

## Verification

- [x] `make test_sidebar` passes all cases, including the new one.
- [x] `make edit-gate` — see the commit's gate report.
- [ ] Goldens not re-recorded: the rendered frames can move (comma grouping,
  smaller value text), and pixel runs are release-only under the current
  working policy.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- The scientific switch is the reference's, not an abbreviation scheme: values
  below 1e11 keep their commas, so a mid-run score reads `12,345` rather than
  `12.3K`.
- `4.5` renders as `4.50` below 10, matching `string.format("%.2f", 4.5)` in
  the reference.
- The old "integer scales only" caution is preserved in spirit by a 0.05
  ladder; text positions and sizes are rounded by `graphics_draw_quad`, so the
  glyphs do not fall between texels.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
