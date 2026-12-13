// draw_work.h — per-frame draw-work counters (#1521)
//
// The proxy for what a flow *costs* on this host, because its clock cannot answer
// that: the headless route is a host software rasteriser and pays nothing for fill,
// so a scoring burst timed 2.527 ms against 2.592 ms for the idle frames before it
// (#1509). Work, unlike time, does not depend on the host: the same build submits
// the same quads and makes the same binds anywhere.
//
// Report these as work, never as milliseconds — the millisecond number is a
// hardware question (docs/qa/hardware-bench.md).
//
// Definitions live in draw_core.c because every host suite that draws already links
// it (test_draw_gameplay, test_shake, test_texture_mapping), so the counters are
// assertable without dragging the GE into a host test.
#ifndef DRAW_WORK_H
#define DRAW_WORK_H

#include <stdint.h>

// One submitted quad, of `area` pixels (w * h), with the colour it was drawn in.
// Alpha < 255 is counted as blended coverage — the term that predicts fill cost.
void draw_work_add_quad(float area, uint32_t color);

// One GE draw call (a flushed quad batch, a rotated fan, a grid strip row, a
// framebuffer blit).
void draw_work_add_batch(void);

// One texture state change (a real bind: the setters early-out when unchanged).
void draw_work_add_bind(void);

// Totals for the current frame.
void draw_work_get(uint32_t *quads, uint32_t *batches, uint32_t *binds, uint64_t *blend_px);
void draw_work_reset(void);

#endif // DRAW_WORK_H
