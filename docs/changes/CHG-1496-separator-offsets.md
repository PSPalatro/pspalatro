---
type: change
status: archived
area: project
tags: [chg, separator,offsets]
created: |
---

# CHG-1496-separator-offsets

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Issue | #1496 (first increment of #1332, under #1494) |
| Owner | build agent |

## What

All eleven overlay widgets stop being repositioned every frame and declare their place instead.
The sidebar separator (node 507) went first as the template; the remaining ten — the score box,
chips, mult, run-info and options buttons, and the hands, discards, wallet, ante and round
tiles — followed once the arithmetic was measured. `ui_update_sidebar_data`'s restoration chain — a per-node `if/else if` ladder that
re-stamped absolute coordinates on eleven widgets on every frame — loses its 507 arm, and the
build declares the offset the layout will use:

    -            } else if (n->id == 507) { // Separator
    -                n->x = 58; n->y = 100; n->w = 10;  n->h = 60;
    -        ov->x = 58;  ov->y = 100;
    +        ov->off_x = 54.0f; ov->off_y = 100.0f;
    +        ov->min_w = 10.0f; ov->min_h = 60.0f;

`layout_vbox` gains the convention `layout_zstack` already had: a child declaring a non-zero
`off_x`/`off_y` is placed at `node->x + off_x, node->y + off_y`. Guarded on non-zero, so every
child that declares nothing — which is every other node on every screen — takes the flow path
unchanged. The declared child still advances the flow cursor, because the container derives its
own height from that cursor (`node->h = cy - node->y`) and skipping it resizes the container.

## Why the offset is 54 and not 58

`off_x`/`off_y` are **relative to the container origin** (`ui.h:53`), while the chain wrote
absolute screen coordinates. Measured inside the running game: the sidebar's zstack origin is
`x = 4`, so the separator's absolute 58 is `54`. The first attempt used 58 and moved the widget
4 px, which the goldens reported as 91 pixels of difference.

## Evidence

    container            before      after
    blinds  (zstack)     over=0      over=0   max=0     byte-exact control
    shop    (vbox)       over=0      over=0   max=0     byte-exact control
    ingame  (zstack)     over=84*    over=175           *unattributed on main; not a control

Measured with the artifacts directory cleared first and the jsons confirmed fresh — the harness
never cleans `artifacts/compare_*.json`, and a stale file from an earlier run reads exactly like
a current result (it produced a phantom `over=44` on shop for several hours of this work).

`make test` 76 PASS / 0 FAIL. PSP build 0 errors. Instrumentation used to obtain the in-game
rect was removed before this commit; it was a `debug_log` write per frame in the draw path, which
perturbs the frame the golden samples.

## The ten that followed

Each takes `off_x = absolute_x - 4` (the measured container origin) and `off_y = absolute_y`:

    504  4, 80   -> 0, 80      520  45, 168 -> 41, 168
    505  8, 128  -> 4, 128     521  86, 168 -> 82, 168
    506 68, 128  -> 64, 128    522  45, 197 -> 41, 197
    502  4, 168  -> 0, 168     523  45, 226 -> 41, 226
    503  4, 210  -> 0, 210     524  86, 226 -> 82, 226

Their sizes need no declaration: each node is created by `ui_spacer(w, h)`, and every one of those
pairs matched its restoration arm exactly.

Re-measured after the conversion, with the artifacts directory cleared and the jsons confirmed
fresh:

    blinds (zstack)   over=0  max=0
    shop   (vbox)     over=0  max=0

## Harness note

Three consecutive golden runs failed with `emulator exited before frame dump` and no artifact. The
cause was a `PSPalatroBGTest/EBOOT.PBP` left inside `build/golden-home` — a mode that never dumps a
frame, which the harness then boots. Clearing the home is what fixes it; clearing only
`artifacts/` does not, which made a deterministic poisoning look like a flake. Check the harness's
`N[BOOT]: Booted ...` line when a capture fails with no artifact.

## Notes

- The other ten widgets in that chain are untouched. They keep their restoration arms because
  `off_x`/`off_y` are declared per node and only 507 declares them.
- `ingame`'s `over=84` on main is unattributed and predates this change; it is not used as
  evidence here.
- The method that resolved the geometry question, for the next increment: dump the node's rect
  inside the running game through `debug_log` (with the log path pointed at `ms0:/debug.log`,
  because the hardcoded `ms0:/PSP/GAME/PSPalatro/` need not exist and the code then falls back to
  a stdout the guest discards), and subtract the origin the dump reveals.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
