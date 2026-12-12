---
type: change
status: archived
area: project
tags: [chg, text,float,bump]
created: |
---

# CHG-1481-text-float-bump

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

§5.8's six DynaText effects are all indexed by **letter position** `k` in the
reference (`text.lua:234` float, `:235` bump, `:214` rotate, `:215-222` pulse,
`:192-194` pop_in, `:188` pop_out), while the port's blitter takes one
`x/y/size/colour` for a whole string: `graphics_draw_text_bmfont` /
`graphics_draw_text` (`src/graphics.c:359`, `:1272` before this slice) walk the
characters with a single uniform `scale`, so no caller could offset an
individual letter. Every text motion in the port was therefore a label-level
approximation — which is why #1481 calls it out as the last unported §5
primitive.

This slice lands the first two effects, `float` and `bump`, as an opt-in
per-letter path and wires them where the eye actually reads them (the HUD values
that move during scoring).

## Approach

**API** — `src/text_effect.h`. `struct TextEffects` carries the flags, one `REAL`
snapshot, `self.scale`, an explicit `pixels_per_tile`, and the two bump
parameters. `text_effect_evaluate(effects, k, reduced_motion)` is a pure
function implementing `text.lua:234`/`:235` with the `:302` draw conversion, and
keeps the reference's *ordering*: bump is assigned after float, so `bump`
**overrides** rather than adds. `reduced_motion` is a parameter, not a read of
`g_settings`, so the maths is drivable both ways from a host test.

**Shared loops** — `src/graphics_text.inc`. The BMFont and generic-font
submission loops moved out of `graphics.c` (which now includes the file at
`src/graphics.c:359`) so a host test can include the same file and assert the
shipping code path rather than an imitation. Entry points:
`graphics_draw_text_effects`, `graphics_draw_text_center_effects`,
`graphics_draw_text_with_shadow_effects`. `NULL` effects, `flags == 0` and
`reduced_motion` are **bit-identical** to the previous renderer, so the refactor
is provably layout-neutral.

**Opt-in** — one field, `node->text_effects` (`src/ui.h`), read in the single
label draw path (`src/ui/ui.c:632`). One clock snapshot per label, so the
stagger comes from `k` alone and the outline (elsewhere) can share the snapshot.
No other label in the tree changes.

**Call sites** (`src/ui/sidebar.c`):

| node | userdata | effect | reference |
|------|----------|--------|-----------|
| running score value | 5 | float | `UI_definitions.lua:220` |
| hand type / "Round score" | 6 | float | `:1334` `hand_name` |
| chips | 7 | float | `:1341` `hand_chips` |
| mult | 8 | float | `:1350` `hand_mult` |
| money | 11 | bump | `:1300` `dollar_text_UI` |

Not in this slice: `pop_in`/`pop_out`, `pulse`, `rotate` (their own rows in
#1481), and the `60*(letter.scale-1)` term — `letter.scale` is 1 here, so that
term is zero by construction.

### The one calibrated number

`TEXT_EFFECT_PIXELS_PER_TILE = 36.5` — screen px per reference unit. Derivation,
from the shipped reference rather than taste: `engine/node.lua:97-98` draws inside
`love.graphics.scale(G.TILESCALE)` with a translate of `units*G.TILESIZE`, the
design window is forced to 960x544 (`main.lua:282`), and `globals.lua:207-208` sets
`TILESIZE = 20`, `TILESCALE = 3.65` — so one reference unit is `20*3.65 = 73`
design px, i.e. **36.5 px at the 480x272 the port renders** (the port's px and the
reference's 480p px are the same space; the sidebar spec's coordinates and the
baked font atlases both assume it).

Predicted vs reference peak displacement, `self.scale = 1`: reference
`0.5*(2+10)*0.005 units = 0.03 units = 2.19 design px = 1.1 px at 480p`; this
implementation `1.09 px` (float) and `1.28 px` (bump) — computed and printed by
the host test.

**Deliberately not re-rounded.** The static path keeps its `roundf` positions
exactly; the animated path adds the offset *after* that rounding and does not
round again. At ~1 px amplitude, quantising the sum would turn a smooth wobble
into a 1-px flicker — and because adjacent letters are ~0.83 of a cycle apart
(`200*k` radians per letter), a rounded per-letter term reads as jitter rather
than motion. The test asserts both halves of that: fractional `y` when animating,
integral `x`/`y` when static.

## Tasks

- [x] API + pure `text_effect_evaluate`, reference ordering preserved
- [x] Move the glyph loops into `graphics_text.inc`; keep the `NULL` path bit-identical
- [x] Opt-in node field + the five HUD label call sites
- [x] Host test driven through the production loops; full suite green
- [x] Per-label opt-in asserted in `test_sidebar.c`, both directions, teeth-checked
- [x] EBOOT builds
- [ ] Sequence/golden confirmation of the on-screen amplitude
- [ ] `pop_in`/`pop_out`, then `pulse`/`rotate` — the remaining #1481 rows

## Verification

- [x] `tests/unit/test_text_effects.c` (new, wired into `TEST_TARGETS` as
  `$(TEF_TARGET)`), 7 checks, all PASS:
  `PASS (a): NULL / flags=0 / reduced_motion are the static quads exactly` ·
  `PASS (b): float shift per letter matches text.lua (:234,:302), spread 1.12 px` ·
  `PASS (c): FLOAT|BUMP == BUMP alone (bump assigns after float)` ·
  `PASS (d): the space consumes k=2; the glyph after it phases as k=3` ·
  `PASS (e): 4/4 animated glyphs keep a fractional y; static stays integral` ·
  `PASS (f): centre path holds its centring (start_x=89.0) with effects on` ·
  `PASS (g): pixels_per_tile=0 and negative text_scale are identities`.
  Check (b) compares against an **independent transcription** of the reference
  formulas, not a call into `text_effect_evaluate`, so it cannot pass by
  agreeing with itself.
- [x] Assertion shown to have teeth: dropping `* k` from the float term in
  `src/text_effect.h` — i.e. reintroducing exactly the label-level defect #1481
  describes — aborts check (b) at `test_text_effects.c:171`,
  `Assertion failed: (fabs(got - want) < 1e-3)`, `RUN_EXIT=134`. Restored, the
  same binary prints `GREEN_RUN_EXIT=0`.
- [x] Full host suite: `make test` → `EXIT=0`, `All suites passed` (504 PASS lines)
- [x] Two link stubs added in `tests/unit/test_stubs.c` for the new entry points,
  weak so `test_text_effects.c`'s strong definitions (via `graphics_text.inc`)
  win — the suites that link `ui.c` without `graphics.c` were otherwise
  undefined-symbol failures
- [x] `make -j8` → `EBOOT PSPalatro v2637_9eb5f981` compiled and deployed
- [x] The five call-site flags are asserted, not merely reviewable: `test_sidebar.c`
  (wired into `TEST_TARGETS` by the base while this branch was in flight) gained
  `assert_text_effect_opt_in()`, which walks the tree that suite already builds and
  checks both directions — ud 5/6/7/8 carry `TEXT_EFFECT_FLOAT`, ud 11 carries
  `TEXT_EFFECT_BUMP`, and eleven neighbouring labels stay 0, so a later blanket
  opt-in fails. `PASS: §5.8 text effects — 4 float + 1 bump opted in, neighbours
  static`
- [x] That assertion shown to have teeth: flipping `mb` (ud 8, mult) to
  `TEXT_EFFECT_BUMP` aborts `test_sidebar` with
  `FAIL: mult (ud=8) text_effects=0x2, want 0x1` plus
  `Assertion failed: (0), function assert_text_effect_opt_in, file test_sidebar.c,
  line 125`, `RUN_EXIT=134`; restored → `RUN_EXIT=0`
- [x] **Golden frames measured, against a base control.** The licensed archive was
  staged into this worktree (`Balatro V0.11/game.love`, gitignored) so the gate
  could run, and both screens compared one invocation each on a cleared
  `build/golden-home`. Two arms, same runtime, only the tree differing:
  - **control** — `github/main` (`df1d5e49`) built in a throwaway worktree:
    `ingame` `over=0 max=3` (`match: true`), `blinds` `over=0 max=0`
    (`match: true`, byte-exact).
  - **this branch** — `ingame` `over=132` (0.101% of the 652-px budget, 4.9x
    headroom), `blinds` `over=116` (0.089%); both `within_tolerance: true`.
  - base-vs-branch frame diff: **132 px on `ingame`, 116 on `blinds`, 100% of
    them inside the sidebar (x 5..110) and inside the band y 83..150** — the score
    box (83-95) and the chips/mult pills (128-158) — with nothing else on either
    frame differing at all. That is the footprint of exactly the five labels this
    change flags, and the big per-channel values (117-238) are glyph strokes
    moving ~1 px, not a fill or a drifted asset.
  - Read: the effect is live and visible at 480x272, it is confined to the labels
    that opt in, and it stays inside the golden's tolerance, so **no re-anchor is
    needed** (`make golden-update` is not warranted for this change).
- [ ] The *geometric* amplitude stays modelled: 1.09 px float / 1.28 px bump are
  arithmetic from the shipped constants, since a frame dump measures which pixels
  moved, not by how much sub-pixel the glyph moved. `TEXT_EFFECT_PIXELS_PER_TILE`
  remains the one number a future measurement can move.
- [ ] Pre-merge gate passes

## Context sync

- [x] No — `docs/animation-requirements.md` §5.8 (the spec) is unchanged and
  remains the single source for these formulas; this record cites it rather than
  restating it. No file ownership, key path or layer change.

## Merged base

The branch was cut at `9eb5f981`; the base moved on, so it carries a merge of
`github/main` (`df1d5e49`, 56 commits) taken before the PR was opened. Two files
conflicted, both resolved by union per the house rules for an append-only index and
a list variable:

- `docs/changes/INDEX.md` — kept both sides' rows, dropped exact duplicates: 142
  rows, all 23 of the base's rows present, this record's row exactly once. The two
  duplicated ids left in the file (`1059`, `1545`) are pre-existing on the base —
  `git show github/main:docs/changes/INDEX.md | grep -c '^| 1545 |'` = 2.
- `tests/unit/Makefile` — `TEST_TARGETS` union: the base's list (which had gained
  `$(SBD_TARGET)` and `$(RSD_TARGET)`) plus `$(TEF_TARGET)`, 79 targets.
- Everything else auto-merged, including `src/ui/ui.c` and `src/ui/sidebar.c`.

Every gate below was re-run on the merged tree.

## Notes

- **The runtime and the control's provenance.** The golden arms ran against this
  worktree's own deploy dir (`PSPalatro-<session>`), whose
  `Balatro.exe` is the archive copied from `~/.config/ppsspp/PSP/game.love`
  (54,536,299 B) through `make deploy-ppsspp`; the flat assets are this worktree's
  own deploy output. The control arm was `refs/remotes/github/main` (`df1d5e49`)
  built in a throwaway worktree with the same archive, and both arms reproduced
  their committed goldens byte-exactly apart from this change — so the runtime is
  not a variable in the measurement. The throwaway worktree and its deploy dir
  were removed afterwards; this worktree keeps its staged archive (gitignored,
  54 MB) for re-verification.

- **`pixels_per_tile` is the calibration knob, and it is per-call.** If a golden
  run shows the HUD wobble reading too strong or too weak, the change is that
  argument, not the formula — the formula must stay the reference's numbers.
- **Same-space assumption.** The 480p equivalence above is what makes 36.5 the
  right constant. If a future screen is drawn into a different scale, it passes
  its own `pixels_per_tile`; nothing is global.
- **`tests/unit` does not rebuild on header-only edits.** The per-suite rules list
  only `*_SRCS`, so `make -C tests/unit <target>` reports success against a stale
  binary after editing `src/text_effect.h`. The teeth check above first appeared
  to pass for exactly that reason. `rm -f tests/unit/<target>` (or `make -C
  tests/unit clean`) before believing a header change was tested.
- **Where the wiring assertion lives changed under this branch, and the record is
  corrected rather than left describing the old tree.** When this slice was first
  written, `SBD_TARGET` (`test_sidebar`) was defined in `tests/unit/Makefile` but
  missing from `TEST_TARGETS` and did not link, so the per-label assertion went
  nowhere and this record said so. The base has since wired `$(SBD_TARGET)` and
  `$(RSD_TARGET)`; the branch was merged onto that tree, and the assertion now
  lives in `test_sidebar.c` — where the sidebar tree is already built.
  `tests/unit/test_text_effects.c` keeps the graphics-layer checks.
- **`test_sidebar` runs one tree below the node-pool ceiling.** Every case in that
  suite allocates a fresh sidebar tree from the host's fixed 384-node pool
  (`src/ui/ui_pool.c`) and none releases one, so a case that builds its own tree
  exhausts the pool, prints `UI NODE POOL EXHAUSTED (384/384)` and then crashes on
  the first NULL node — which is precisely what the assertion's first version did.
  It now runs on an existing case's tree for that reason. The hazard is
  pre-existing (a future case in that file inherits it); `ui_pool_init()` between
  cases, or releasing a tree, is the fix and is not attempted here.
- **Only `float` and `bump` are flagged.** The `TextEffectFlags` enum is the
  extension point; `pulse`/`rotate` need `offset_x`/rotate support in
  `TextLetterTransform` (already declared) and a per-letter `scale` that is not
  identity.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
