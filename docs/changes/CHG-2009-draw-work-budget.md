---
type: test
status: done
area: project
tags: [perf, motion, instrumentation]
---

# CHG-2009-draw-work-budget

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

#1482's tracker left the frame budget for adding motion unmeasured, and the only
existing instrument had already produced a counter-intuitive result: #1509 pointed
the #1480 per-frame phase-split timer at a real flow and measured a scoring burst at
2.527 ms against 2.592 ms for the 200 idle frames before it — draw 1.714 vs 1.815.
The burst looked **cheaper** than idle, and the only outlier was audio.

That is not a timer defect. The headless route is a software rasteriser on the CPU,
and PSP fill cost is bandwidth into VRAM, for which a CPU rasteriser has no
equivalent term. The clock cannot separate "this motion costs 0.3 ms" from "this
motion costs nothing here". So the request in #1482 was never "add a number" — it was
"decide what can be measured here".

## Approach

Counts, not milliseconds: quad / batch / bind / blended-pixel counts are portable,
and blended pixels in particular are the term that predicts fill cost.

The finding, which the suite records rather than works around: **the budget cannot
be measured on the host, for a structural reason.** #1521 put the counters in
`src/draw_work.h` with the definitions in `draw_core.c`, which every host suite
links — but all seven call sites are in `src/graphics.c`, the PSP implementation. It
does not compile for the host, and no host target links it: `graphics_flush_quads`
and `graphics_begin_draw` are weak stubs in `test_stubs.c` that return without
drawing. Under `-DHOST_TEST` the counters are defined, linkable, and never
incremented. The instrument sits one layer below anything a test can drive.

`test_draw_gameplay` only ever asserted the counters against synthetic values, which
is why the gap was invisible: that proves the arithmetic, not that any real flow
reaches it.

Making the budget measurable means moving the counting up to the `ui_*` / card /
booster helpers, or giving `graphics.c` a host draw path that counts. That is a real
change to the draw layer and is deliberately **not** made here: #1482 rules out
rewriting the animation system, and moving instrumentation across a layer boundary
is a design decision, not a side effect of a measurement request.

## Tasks

- [x] Establish why the existing millisecond instrument cannot price fill on the host
- [x] Confirm `graphics.c` does not compile for the host, with no host copy of `stb_image.h`
- [x] Confirm the `graphics_*` host stubs return without drawing
- [x] Pin the invariants a future flow measurement will depend on
- [x] Make an all-zero table a loud failure rather than a quiet pass
- [x] State in the source what the numbers can and cannot decide

## Verification

**The tripwire fires.** Simulating the instrument going live — replacing the sum of
the four flows' real quad counts with `4u` — makes the suite exit **rc=1** with
`FAIL: real draws now reach the counters (4 quads)` and the instruction to fill in
the budget table rather than relax the assertion. Restored, **rc=0**.

That assertion looks pointless and is the point. If someone wires `graphics.c` into a
host target, or lifts the counters to the `ui_*` layer, the test fails and says what
to do next. A table of zeros is the failure mode that made this gap invisible in the
first place, so it must never pass quietly.

Baseline run prints:

```
PASS: counters start at zero
PASS: 2 quads / 1 batch / 1 bind / 100 blended px, reset clears
PASS: all four flows drive cleanly and submit no counted work —
      confirming the counters sit in graphics.c (PSP-only, not linked
      under -DHOST_TEST), so the budget is NOT measurable yet.
```

I re-verified the three structural claims on this branch rather than taking them from
the record: `stb_image.h` exists on this machine only under `pspdev/psp/include`, so
there is no host copy for `graphics.c` to include; `graphics_flush_quads` and
`graphics_begin_draw` are both `__attribute__((weak))` and empty; and every
`draw_work_add_*` call site in `src/` is in `graphics.c`.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

There is no `docs/design/specs/motion.md` in the corpus, so nothing there needed
touching. I nearly ticked that box on the strength of a link I intended to write.

## Notes

The gap this records is still open and still needs an owner's decision: the
instrumentation has to move across a layer boundary. #1482 rules out rewriting the
animation system, so that decision belongs to whoever owns the draw layer.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]