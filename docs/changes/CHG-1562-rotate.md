---
type: change
status: archived
area: project
tags: [chg, rotate]
created: |
---

# CHG-1562-rotate

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

#1481 landed §5.8's `float` + `bump` as a per-letter path (`docs/changes/CHG-1481-text-float-bump.md`) and named three rows as remaining. This is the second of them: `rotate`, filed as #1562 because the record id is the issue id and a second landing needs its own issue (`CHG-1551`).

The reference rotates **each letter about its own centre** (`engine/text.lua:215`, inside `align_letters`):

```lua
letter.r = (self.config.rotate == 2 and -1 or 1)
         * ( 0.2*(-#letters/2 - 0.5 + k)/#letters
             + (G.SETTINGS.reduced_motion and 0 or 1)*0.02*math.sin(2*G.TIMERS.REAL + k) )
```

So it is a **positional fan**, not a tilt: the term is linear in `k` and divided by the letter count, the extremes are ±0.2·(N/2−0.5)/N rad (±0.092 rad ≈ 5.3° at 12 letters), the middle letters stay near upright, and `rotate = 2` mirrors it (`dir = −1`). Under reduced motion the fan **stays** and only the 0.02 rad wobble goes — the opposite of `float`/`bump`, which that setting zeroes outright.

In the port the blitter submitted axis-aligned quads and the text path never rotated anything: `graphics_draw_rotated_quad` existed (`src/graphics.c:1002`, used by the card paths) but no text caller reached it.

## Approach

**API** (`src/text_effect.h`) — a `TEXT_EFFECT_ROTATE` bit, a `rotate` field on `TextLetterTransform` (radians, about the glyph centre, which is where `graphics_draw_rotated_quad` places its pivot), a `rotate_dir` on `TextEffects` (`+1` default, `−1` for the reference's `rotate == 2`, `0` meaning identity), and a `letter_count` parameter — the formula divides by `#letters`, so the function needs it and the glyph loop passes `strlen`. `text_effect_evaluate`'s gating became **per effect**: `float`/`bump` keep their `reduced_motion` factor, `rotate`'s fan does not, and a `flags == 0` struct is still identity.

**Glyph loop** (`src/graphics_text.inc`) — `graphics_text_per_letter()` now answers "does this label need the per-letter path at all", which is true for a rotating label even under reduced motion. A glyph whose transform rotates is submitted through `graphics_draw_rotated_quad`; every other glyph keeps the existing `graphics_draw_quad` path, and `NULL`/flags-0 output is bit-identical to the static renderer (check (a) covers the non-rotating cases, and check (h) asserts the rotated path never moves the glyph box). The advance and the centre shift still come from the *unrotated* dims, so a rotated letter cannot move its neighbours (text.lua:309 advances by `letter.dims.x` regardless).

**Call site** — the HUD blind name (`src/ui/sidebar.c`, ud 3). The reference's `HUD_blind_name` is `rotate = true` **and** `float = true` (`UI_definitions.lua:1208`), so it takes `TEXT_EFFECT_FLOAT | TEXT_EFFECT_ROTATE`. It is the right first site because it is on screen at the goldens' frame 120: the transient labels (redeem, pack prompts) cannot be captured in a single frame.

Not in this slice: the pack/redeem labels (`:1644`, `:1647`, `:1690`, `:1693`, `card.lua:1829-1830`) — those carry `pop_in` as well and land with the `pop_in`/`pop_out` slice. `pulse` remains (its trigger semantics already landed as a text_size pulse in `#1543`; the per-letter wavefront does not).

## Measured amplitude

From the suite's own transcription (`peak at scale 1.0 / 12 letters`), at `self.scale = 1`:

| effect | peak |
|--------|------|
| float | 1.09 px (vertical) |
| bump | 1.28 px (vertical) |
| rotate | **0.112 rad = 6.40°** (fan 0.092 + wobble 0.02) |

The fan is monotone across the word and signed either side of centre — check (h) asserts both (`-0.063..0.061 rad` for a 4-letter string, strictly increasing in `k`).

## Tasks

- [x] `TEXT_EFFECT_ROTATE`, `rotate` on the transform, direction, letter count
- [x] Per-effect `reduced_motion` gating (the fan survives it)
- [x] Rotated-quad path in the glyph loop; static path bit-identical; layout untouched
- [x] Wire the HUD blind name (`rotate = true, float = true`, `:1208`)
- [x] Host checks (h)-(k) + the sidebar assertion extended to ud 3
- [ ] Price the batch cost the rotated path introduces — **not priced here**; the
      flush-per-glyph shape is recorded in Notes and #1521's `draw_work` counters
      are the instrument, but no measurement was taken in this slice
- [ ] Pack/redeem labels — with the `pop_in`/`pop_out` slice
- [ ] Sequence frames for the fan in motion (blocked on #1479's capture machinery, per #1481)

## Verification

**Host suite** — `make test` on a cleaned `tests/unit` (so the restored rule below is exercised, not a stale binary): `All suites passed`, **535 PASS lines**, `TEST_EXIT=0`. The suite prints:

```
── §5.8 per-letter text effects (#1481 float/bump, #1562 rotate) ──
PASS (a): NULL / flags=0 / reduced_motion are the static quads exactly; static never rotates
PASS (h): rotate fans per letter (-0.063..0.061 rad, monotone), box unmoved
PASS (i): reduced_motion keeps the fan, drops the wobble (all 4 letters differ)
PASS (j): rotate_dir=-1 mirrors the fan; dir=0 is identity
PASS (k): FLOAT|ROTATE applies both terms independently
peak at scale 1.0 / 12 letters: float 1.09 px, bump 1.28 px; rotate 0.112 rad (6.40 deg)
OK: §5.8 text effects — per-letter float/bump/rotate, opt-in, layout-neutral
```

and from `test_sidebar`:

```
PASS: §5.8 text effects — 6 labels opt in (1 float+rotate, 4 float, 1 bump), neighbours static
```

Checks (h)-(k) compare against an **independent transcription** of `text.lua:215`, not a call into the implementation, so they cannot pass by agreeing with themselves.

**Teeth** — dropping the fan's `/n` in `src/text_effect.h` (turning the positional fan into a uniform lift, i.e. the label-level approximation this issue is about) aborts check (h) at `test_text_effects.c:349`, `Assertion failed: (fabs((double)g_rot[i].angle - want) < 1e-5)`, `RUN_EXIT=134`; restored, the same binary prints the peak line above and exits 0.

**Golden frames** — measured on `blinds`, one screen per invocation, `build/golden-home` cleared between runs, against the archive staged into this worktree:

| arm | pixels over tolerance (budget 652) | ratio | max channel diff | verdict |
|-----|-----------------------------------|-------|------------------|---------|
| control `github/main` `df1d5e49`, same runtime | 0 | 0.000% | 0 | `match: true` (byte-exact, slice 1's session) |
| this branch | **222** | 0.170% | 238 | `within_tolerance: true` |

Attribution — base-vs-branch frame diff: **222 px, 100% inside the sidebar** (x 8..110), in the band **y 14..150**: the header row the blind name occupies plus the score/chips rows slice 1 already moved (slice 1 alone moved 116 px there). Nothing outside the sidebar differs on either frame, so the delta is the two labels that opt in and no other draw.

Determinism — the same screen captured twice on this branch is **byte-identical** (`797eb635f58c94d685dbe4e70865712f6aa09ab109981edbdf77ba3f84f4b9b1` twice). That answers the question slice 1 left implicit: the `REAL`-driven terms (`float`, and now rotate's wobble) are stable at the harness' frame 120, so a golden that contains them still reproduces.

`make -j8` → `EBOOT PSPalatro v2699_8a33d199` (the branch head before this record's commit), clean.

## The rule my earlier merge dropped (found here, fixed here)

Deleting the suite's binary before rebuilding it — the habit recorded after #1481 — surfaced a real breakage this branch inherits: **`tests/unit/Makefile` on `main` has no `$(TEF_TARGET): $(TEF_SRCS)` rule.** My merge of `github/main` into #1481 (`8af48467`) rebuilt the conflicted Makefile from the two refs and re-added the suite's *variables* and its `TEST_TARGETS` entry but not its *build rule*, which lived further down the file.

Consequence on `main`: `make` falls through to its built-in `%: %.c` rule, which compiles `test_text_effects.c` **without `test_stubs.c`**, so the link dies with `Undefined symbols: _g_settings` instead of building the suite. It stayed invisible because the binary already existed: `make test` ran the previous build and printed `All suites passed`. The failure appears on any clean tree — a fresh clone, CI's Linux job, `make -C tests/unit clean`.

Restored in this branch, next to the `$(FLT_TARGET)` rule, with the reason in a comment. Evidence it was the cause and not a guess:

- `make -C tests/unit -n test_text_effects` on `main` printed make's built-in rule and *no* `test_stubs.c` (and no `-lm`);
- rebuilding from a deleted binary on `main`'s Makefile failed exactly as predicted: `_g_settings` undefined, referenced from the suite and from `graphics_draw_text_*` in the same object;
- with the rule restored, the same clean rebuild links and the suite runs (`RUN_EXIT=0`), and the full `make test` above was run after `make -C tests/unit clean`.

## Context sync

- [x] No — `docs/animation-requirements.md` §5.8 stays the single source for these formulas and this record cites it rather than restating it. No file ownership, key path or layer change. The spec's §5.8 row for `rotate` is unchanged; only its C home is new.

## Notes

- **The rotated path costs a batch per glyph.** `graphics_draw_rotated_quad` calls `graphics_flush_quads()` and loads a fresh model matrix per quad, so a rotating string submits N batches instead of one. The labels that rotate are short (a blind name, a pack prompt), and the frame-log counters landed by #1521 (`draw_work`: `quads`/`batches`/`binds`) are what would price it if a rotating label ever grows — that is the open design question #1481 flags, and this slice does not answer it beyond noting the shape.
- **The rotated submission takes integer atlas coordinates**, because that is `graphics_draw_rotated_quad`'s signature (the card paths use it the same way). The axis-aligned path's `-0.001` UV epsilon is therefore absent on rotated glyphs, so a rotated quad can sample the atlas' 1px gutter at its edges — a 1-px edge artefact at worst, and one the golden capture below is sensitive to. If it ever shows, the fix is a float-UV rotated entry point, not a change to the epsilon.
- **`letter_count` is `strlen`, i.e. bytes.** The reference divides by the UTF-8 `#letters`; the port's renderer is byte-indexed by design (`text_effect.h` records the contract), so a non-ASCII label would divide by its byte count. No shipped label here is non-ASCII.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
