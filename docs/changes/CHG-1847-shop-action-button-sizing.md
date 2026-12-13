# CHG-1847-shop-action-button-sizing

## The shop's Next Round and Reroll buttons were sized wrong

## Symptom

The two action buttons at the bottom of the shop were wrong in both
directions over the course of this work:

- Originally, `min_w` was a hardcoded `86`, which **clipped** the labels.
- The spec value of `115` fixed the clipping but made them **too wide** — the
  user rejected it: "at the moment, the shop buttons are too wide".
- A leading `U+25B8` (`▸`) appeared in the label source. The body font has no
  glyph for it, so it contributed measured advance but no pixels, leaving a
  phantom gap that pushed the visible text off-centre.

## Fix

Both buttons are now sized from the rendered text:

```c
nb->min_w = (int)graphics_get_text_advance("Next Round") + 16;
rb->min_w = (int)graphics_get_text_advance("Reroll $5") + 16;
```

with a floor of `48` so a font fallback can never collapse the button. The
`U+25B8` prefix is removed.

The two rejected constants bracket the correct answer; measuring removes the
guesswork rather than picking a third number. `graphics_get_text_advance()`
indexes its advance table **by byte**, so it is unsafe for multi-byte UTF-8 —
the current labels are ASCII, and broadening that to the whole font is a
separate change, not folded in here.

## Golden re-recorded

`tests/integration/golden/golden.json` (shop entry only),
`shop_frame_120.png` and `shop_frame_120.raw` are regenerated with
`make golden-update GOLDEN_UPDATE_ARGS="--screens shop:3"`.

Two things worth recording about that:

1. **The previous anchor was 88 builds stale** (`v0.14.2-1268-g4b24f7ff`).
   Any pixel measurement taken against it described build 1268, not the build
   under test — including the intermediate measurements made while diagnosing
   this bug, which are therefore not evidence for any particular width.
2. `make golden-update` re-captures each anchor and reverts it if the two
   captures disagree. It reported `verified against its own anchor: 0 px over
   tolerance` before keeping the new one. This matters: a capture is not
   deterministic, and a flaky one silently redefines the baseline (#1534).

Note that `GOLDEN_UPDATE=1` passed to `golden-test` does **not** update — it
runs as a comparison and exits non-zero on a difference. Use `golden-update`.

## Evidence

- Build: exit 0.
- Unit suite: 42/42, exit 0.
- `make golden-test GOLDEN_SCREENS="shop:3"`: `pixel_ratio_over_tolerance: 0.0`,
  `GOLDEN PASS [shop]`.
- **Not play-verified on device.** The capture shows the buttons are correctly
  proportioned to their labels; whether the user is happy with the resulting
  size on the real screen is a judgement this change does not get to make for
  them.
