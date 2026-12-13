#!/usr/bin/env python3
"""Summarise the per-frame timing log from a PSP run.

Usage:
    scripts/frame-log-summary.py <debug.log> [--worst 8] [--burst-factor 2.0]

Reads the JSONL ``frame_end`` rows written by the frame logger
(``src/debug_log_cats.c``: frame, audio_us, input_us, update_us, draw_us,
total_us) and reports the **relative** per-phase CPU split, the worst frames, and
the burst windows — contiguous runs of frames whose total exceeds
``--burst-factor`` times the median, which is what a scoring/opening animation
looks like in this log.

These are emulator microseconds on a host rasteriser and the QA guest runs
unthrottled, so the numbers are *relative*, never a PSP frame budget. The method
and its limits are in ``docs/performance_gameplay_2026-09.md``.
"""

import argparse
import json
import statistics
import sys

PHASES = ("audio_us", "input_us", "update_us", "draw_us")


def load_rows(path):
    """Every JSONL record. Callers filter by event: the timing rows are
    `frame_end`, the #1521 counters arrive as separate `draw_work` rows."""
    rows = []
    with open(path, "r", errors="replace") as fh:
        for line in fh:
            line = line.strip()
            if not line.startswith("{"):
                continue
            try:
                rows.append(json.loads(line))
            except ValueError:
                continue
    return rows


def pct(vals, q):
    """Percentile by nearest-rank; empty -> 0."""
    if not vals:
        return 0.0
    ordered = sorted(vals)
    idx = min(len(ordered) - 1, max(0, int(round(q * (len(ordered) - 1)))))
    return float(ordered[idx])


def burst_windows(rows, factor):
    """Contiguous runs of frames whose total_us >= factor * median(total_us)."""
    med = statistics.median([r.get("total_us", 0) for r in rows]) if rows else 0
    if med <= 0:
        return [], med
    out, run = [], []
    for r in rows:
        if r.get("total_us", 0) >= factor * med:
            run.append(r)
        elif run:
            out.append(run)
            run = []
    if run:
        out.append(run)
    return out, med


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("logfile")
    ap.add_argument("--worst", type=int, default=8, help="worst frames to list")
    ap.add_argument("--burst-factor", type=float, default=2.0)
    ap.add_argument("--top-bursts", type=int, default=5)
    args = ap.parse_args()

    rows = load_rows(args.logfile)
    frames = [r for r in rows if r.get("e") == "frame_end"]
    if not frames:
        print("no frame_end rows in %s — wrong file, or the log never flushed" % args.logfile,
              file=sys.stderr)
        return 2

    totals = [r.get("total_us", 0) for r in frames]
    print("frames: %d  (~%.1f s at 60/s)  file: %s" % (len(frames), len(frames) / 60.0, args.logfile))
    print()
    print("%-10s %9s %9s %9s %9s" % ("phase", "median", "p95", "max", "share"))
    total_med = statistics.median(totals) or 1
    for ph in PHASES + ("total_us",):
        vals = [r.get(ph, 0) for r in frames]
        print("%-10s %8.3f %8.3f %8.3f %8.1f%%"
              % (ph, statistics.median(vals) / 1000.0, pct(vals, 0.95) / 1000.0,
                 max(vals) / 1000.0,
                 100.0 * statistics.median(vals) / total_med))
    print()
    print("worst frames by total_us (ms):")
    for r in sorted(frames, key=lambda r: -r.get("total_us", 0))[:args.worst]:
        print("  frame %-6s total %7.3f  (a %6.3f i %6.3f u %6.3f d %6.3f)"
              % (r.get("frame"), r.get("total_us", 0) / 1000.0,
                 r.get("audio_us", 0) / 1000.0, r.get("input_us", 0) / 1000.0,
                 r.get("update_us", 0) / 1000.0, r.get("draw_us", 0) / 1000.0))

    bursts, med = burst_windows(frames, args.burst_factor)
    print()
    if not bursts:
        print("bursts: none >= %.1fx the median (%.3f ms) — the run never left idle"
              % (args.burst_factor, med / 1000.0))
    else:
        bursts.sort(key=lambda run: -max(r.get("total_us", 0) for r in run))
        print("bursts (>= %.1fx median %.3f ms): %d" % (args.burst_factor, med / 1000.0, len(bursts)))
        for run in bursts[:args.top_bursts]:
            peak = max(run, key=lambda r: r.get("total_us", 0))
            print("  frames %s..%s  len %4d  peak %7.3f ms on frame %s  (draw %6.3f)"
                  % (run[0].get("frame"), run[-1].get("frame"), len(run),
                     peak.get("total_us", 0) / 1000.0, peak.get("frame"),
                     peak.get("draw_us", 0) / 1000.0))

    # #1521: work, not time. Microseconds on this host are a rasteriser artefact —
    # a scoring burst timed cheaper than idle — so a flow's cost is only comparable
    # as counts of what it submits.
    work = [r for r in rows if r.get("e") == "draw_work"]
    if work:
        print()
        print("draw work per frame (#1521) — counts, host-independent:")
        print("%-10s %9s %9s %9s %9s" % ("counter", "min", "median", "p95", "max"))
        for key in ("quads", "batches", "binds", "blend_px"):
            vals = [r.get(key, 0) for r in work]
            print("%-10s %9d %9.1f %9d %9d"
                  % (key, min(vals), statistics.median(vals), pct(vals, 0.95), max(vals)))
        print("  (a flow that ADDS draws moves these; motion that repositions existing"
              " sprites legitimately does not)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
