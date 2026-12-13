---
type: change
status: archived
area: graphics
tags: [chg, draw,work]
created: |
---

# CHG-1521-draw-work

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |

## Context

`#1521`: a motion change had no host-measurable cost, and the check the docs recommended —
time the flow before and after — was measured and is dead. #1509 drove a scoring burst
through the per-frame instrument and the burst came back **cheaper than idle** (2.527 ms
median against 2.592 ms for the 200 frames before it, draw 1.714 vs 1.815 ms), because the
headless route is a host software rasteriser and pays nothing for fill.

The proxy that survives that is how much **work** a flow submits, and nothing counted it:
`grep` for quad/bind/coverage counters in `src/` found only the drawing functions. This
lands the counters, so `#1481` (per-letter text) has a host check that means something.

## What landed

| piece | why |
|-------|-----|
| `src/draw_work.h` + counters in `src/draw_core.c` | `quads`, `batches` (GE draw calls), `binds` (real texture state changes — the setters early-out when unchanged), `blend_px` (summed area of partly-transparent quads, the term that predicts fill). Defined in `draw_core.c` because every host suite that draws already links it, so the counters are assertable without the GE |
| six call sites in `src/graphics.c` | the quad path (`graphics_draw_quad`), the rotated fan, the grid strips, `graphics_flush_quads` (one batch), and both texture setters (binds) |
| the per-frame `draw_work` log | emitted from `game_debug_tick_mark()` at the draw mark, cleared by `game_debug_tick_start()` — both already in `draw_core.c`, so **no `src/main.c` change and no protected-file gate** |
| a case in `tests/unit/test_draw_gameplay.c` | 2 quads / 1 batch / 1 bind / 100 blended px, then reset — the counters proved by arithmetic, since the log path is not host-assertable |
| `scripts/frame-log-summary.py` | now reports the counters beside the timing table (its loader no longer filters to `frame_end`, which had silently dropped every `draw_work` row) |
| `docs/performance_gameplay_2026-09.md` | the section that told `#1481` it "may assume the relative check" now records that the timing check was measured dead and points at the counters instead |

## Evidence

Host suite: **76 PASS, 0 FAIL** including the new case; PSP build rc=0 (the only build that
compiles `graphics.c`). Then the #1509 flow on the QA build — 4643 `draw_work` lines over
4650 frames:

```
counter          min    median       p95       max
quads            420     509.0       573       582     (53 distinct values)
batches           42      68.0        74        75
binds             39      62.0        68        68
blend_px       63369  123935.0    142616    160921     (156 distinct values)
```

and the flow against the idle window before it:

| window | quads (median) | batches | binds | blend_px (max) |
|--------|----------------|---------|-------|----------------|
| scoring burst f846..f1933 | 563 | 73 | 68 | **160921** |
| idle f646..f845 | 570 | 74 | 68 | 127365 |

The honest reading, and the reason this is worth recording: **`blend_px` is the counter that
moves with motion, and the submitted-quad count is not.** The scoring animation raises blended
coverage ~26% above the idle maximum (160921 vs 127365) while the number of quads it submits
stays flat (563 vs 570) — it *repositions* sprites that were already being drawn. That is
exactly the distinction `#1481` needs: per-letter text *adds* draws, so it will move the quad
count, whereas translating a card will not.

## The bug verification caught

The first version passed `int64_t` values to `debug_log_event`. That API reads `_i` values as
`int` (`va_arg(args, int)`), so each 64-bit value skewed the next argument: the line emitted
`quads` and stopped, silently — the other three counters existed, were correct, and never
reached the log. The host case cannot catch this (the log path is PSP-only), so it was the QA
run that found it, by the fields being *absent* rather than zero. Fixed, re-run, all four
fields present; the trap is commented at the call site.

## The second link obligation (caught by the gate, not by me)

`graphics.c` is *also* compiled into the visual test's unity blob
(`tests/visual/test_card_render`), which does not link `draw_core.c` — so adding calls inside
`graphics.c` broke `make test-visual` with `undefined reference to draw_work_add_bind` while the
EBOOT, the host suite and the fast lane all stayed green. The repo's own answer for this class is
the test's no-op stub block (it already keeps one for #1452's reload fan-out for exactly this
reason), so the counters get three stubs there. Recorded because the failure mode is a property
of the build graph, not of this feature: **any call added inside `graphics.c` is a link
obligation for every build that unifies that file.**

## What this does not do

- **No milliseconds.** The counters are work; the ms number remains a hardware question
  (`docs/qa/hardware-bench.md`, `scripts/bench-log-report.py`).
- **It cannot see motion that reuses sprites** — see the table above. Comparing quads across
  two builds of a flow is only meaningful when the change alters what is *submitted*.
- It adds no rendering behaviour and no release-build cost beyond four increments per quad and
  four integers per frame behind the existing `DBG_CAT_FRAME` gate.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
