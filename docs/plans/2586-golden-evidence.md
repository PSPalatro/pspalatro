# Plan: #2586 — a mismatch keeps the frame it compared

**Current** — the plan being implemented for #2586; once merged it is the record of the decision.
**Issue:** https://github.com/scotthawes/PSP-latro/issues/2586
**Found while:** verifying the landing gate's pixel half (#2574) and failing to explain #2585.

## Goal

A failed golden comparison should hand over three things: the verdict, the frame that produced it, and where in that frame the two differ. Today it hands over the first and destroys the rest.

## Why now

*(Corrected during review: the frame is not in a `mktemp` workdir that is removed —
it lives in the PPSSPP home, which `golden-sweep` deletes between attempts, and it
is never copied into the artifacts directory. The cost below is unaffected.)*

The cost is measured, not hypothesised. Locating a 3.18 % mismatch cost **one extra boot**; establishing that the render is deterministic cost **four**; and the 969 px question in #2585 is *unanswerable* because the frame and the binary that produced the one passing capture are gone.

`compare_<screen>.json` already survives the run. It says `pixels_over_tolerance: 969` and nothing about where — which is the difference between "a rendering regression" and "a version label", and the only way to tell is a re-capture.

## The seam

The comparison is inline Python inside `tests/integration/ppsspp_headless_smoke.sh` (a heredoc), so nothing about it can be tested without an emulator. Extracting it is what makes this ticket testable at all, so the extraction is the first step, not a cleanup afterwards:

```
tests/integration/golden/compare_frames.py
    --pairs "<captured>:<golden>[::<captured>:<golden>…]"
    --tolerance <int> --ratio <float> --out <json> --screen <name>
```

Exit: `0` within tolerance · `1` mismatch · `2` could not compare (size mismatch, bad args).

JSON gains one field per frame:

```json
"bbox": {"x": 424, "y": 3, "w": 6, "h": 3, "pixels_over_tolerance": 7}
```

`bbox` describes the pixels **over tolerance**, so it is empty (`w`/`h` 0) on a pass. Nothing else about the shape changes: a passing run must still print exactly what it prints today, because the `golden-test` / `golden-sweep` output is compared by eye across runs.

## Retention

On a mismatch or a could-not-audit, copy the captured `.raw` beside the verdict as `<screen>_captured.raw` and name it in the output, the way the passing path already prints `captured: …`. Not on a pass: 510 KB per screen per run is how an artifacts directory becomes landfill.

## Tests (no emulator)

Synthetic 480×272×4 frames driven through `compare_frames.py`:

| case | expectation |
|---|---|
| identical | exit 0, `within_tolerance: true`, empty bbox |
| a 40×20 patch (800 px) over the ratio budget (652) | exit 1, bbox exactly `120,60 40×20`, count 800 |
| one pixel under the per-pixel tolerance | exit 0, count 0 |
| size mismatch | exit 2, `error` in the JSON |
| two pairs, one failing | exit 1, both frames reported, failing one has the bbox |

Wired as `check-golden-compare` in `tests/unit/checks/`, beside `check-golden-capture` from #2580.

## Order

1. plan (this file), committed first
2. `check_golden_compare.sh` — red
3. `compare_frames.py` — green
4. swap the heredoc for the module; retention on failure. *The first test asserted that a 3-pixel patch fails — it does not: the verdict is a ratio (0.5 % of 130,560 = 652 px), so three pixels pass by design. The test was corrected, not the rule.*
5. `check-golden-capture` still passes; `check-doc-index`, `check-chg-record`
6. `code-review` before the PR

## Out of scope

- Explaining #2585. This ticket makes the next attempt possible; it does not perform it.
- Retention on pass, and any compression of the retained frame.
