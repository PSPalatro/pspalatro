#!/usr/bin/env python3
"""compare_frames.py — compare dumped PSP frames against their goldens (#2586).

Extracted from the inline heredoc in ppsspp_headless_smoke.sh for one reason: the
arithmetic that decides "does this match" and "where does it differ" could only be
exercised by booting PPSSPP, which made a two-line change to it a five-minute
test. `tests/unit/check_golden_compare.sh` drives this file against synthetic
480x272x4 buffers instead.

The frame is 480x272, four bytes per pixel, written by the guest's framebuffer
dump. Comparison is a per-pixel max-channel difference against `--tolerance`, and
the verdict is the count of pixels over it against `--ratio` of the frame — the
rule the suite has always used, unchanged here.

NEW IN #2586: `bbox`. A count of 969 says a picture changed; it does not say where,
and "where" is the difference between a rendering regression and a moved glyph.
Every frame in the result carries the tightest rectangle around the pixels over
tolerance (empty on a pass).

Usage:
    compare_frames.py --pairs "<cap>:<gold>[::<cap>:<gold>…]" \\
        --tolerance 8 --ratio 0.005 --out compare_menu.json --screen menu

Exit codes: 0 within tolerance · 1 mismatch · 2 could not compare (bad args, a
frame that is not 480x272x4, a missing file). Exactly the harness's three verdicts,
so "we could not look" never masquerades as "it looks wrong".
"""

from __future__ import annotations

import argparse
import json
import sys

W, H, CH = 480, 272, 4
EXPECTED = W * H * CH
N = W * H


def compare_one(cap_path: str, gold_path: str, tol: int, ratio: float) -> dict:
    try:
        with open(cap_path, "rb") as handle:
            captured = handle.read()
        with open(gold_path, "rb") as handle:
            golden = handle.read()
    except OSError as exc:
        return {"error": f"{exc}"}

    if len(captured) != EXPECTED or len(golden) != EXPECTED:
        return {
            "error": f"size mismatch: captured={len(captured)} "
                     f"golden={len(golden)} expected={EXPECTED}"
        }

    bad = 0
    max_pix_diff = 0
    total_abs = 0
    min_x = W
    min_y = H
    max_x = -1
    max_y = -1

    for y in range(H):
        row_a = captured[y * W * CH:(y + 1) * W * CH]
        row_b = golden[y * W * CH:(y + 1) * W * CH]
        for x in range(W):
            base = x * CH
            d = max(abs(row_a[base + c] - row_b[base + c]) for c in range(CH))
            if d > max_pix_diff:
                max_pix_diff = d
            total_abs += d
            if d > tol:
                bad += 1
                if x < min_x:
                    min_x = x
                if x > max_x:
                    max_x = x
                if y < min_y:
                    min_y = y
                if y > max_y:
                    max_y = y

    if bad:
        bbox = {"x": min_x, "y": min_y, "w": max_x - min_x + 1, "h": max_y - min_y + 1,
                "pixels_over_tolerance": bad}
    else:
        # A pass has no region to name. Reporting 0,0,0,0 rather than omitting the
        # key keeps every reader's shape identical.
        bbox = {"x": 0, "y": 0, "w": 0, "h": 0, "pixels_over_tolerance": 0}

    return {
        "match": bad == 0,
        "within_tolerance": bad <= ratio * N,
        "max_channel_diff_any_pixel": max_pix_diff,
        "pixels": N,
        "pixels_over_tolerance": bad,
        "pixel_ratio_over_tolerance": round(bad / N, 6),
        "mean_abs_channel_diff": round(total_abs / (N * 4), 4),
        "bbox": bbox,
    }


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(add_help=True)
    parser.add_argument("--pairs", required=True,
                        help='"<captured>:<golden>" or several joined by "::"')
    parser.add_argument("--tolerance", type=int, default=8)
    parser.add_argument("--ratio", type=float, default=0.005)
    parser.add_argument("--out", default="")
    parser.add_argument("--screen", default="?")
    args = parser.parse_args(argv[1:])

    pairs = [p for p in args.pairs.split("::") if p]
    if not pairs:
        print("compare_frames: --pairs is empty", file=sys.stderr)
        return 2

    frames = []
    for pair in pairs:
        # A Windows path is not a case here: these are POSIX paths produced by the
        # harness from its own workdir.
        if ":" not in pair:
            print(f"compare_frames: pair is not <captured>:<golden>: {pair}", file=sys.stderr)
            return 2
        cap, gold = pair.split(":", 1)
        result = compare_one(cap, gold, args.tolerance, args.ratio)
        result["frame"] = cap.rsplit("_", 1)[-1].replace(".raw", "")
        frames.append(result)

    if len(frames) == 1:
        # The legacy single-frame verdict shape, plus bbox.
        verdict = dict(frames[0])
    else:
        errored = [f for f in frames if "error" in f]
        if errored:
            verdict = {"error": errored[0]["error"]}
        else:
            # EVERY frame must be within tolerance: a sequence whose last frame
            # regressed while the first did not is the failure a sequence golden
            # exists to catch, and `any` would pass it.
            verdict = {
                "frames": frames,
                "match": all(f["match"] for f in frames),
                "within_tolerance": all(f["within_tolerance"] for f in frames),
            }

    # `--screen` is part of the verdict: a file named compare_<screen>.json that
    # does not say which screen it judged is one rename away from being read as
    # another screen's verdict.
    verdict.setdefault("screen", args.screen)

    text = json.dumps(verdict)
    if args.out:
        try:
            with open(args.out, "w", encoding="utf-8") as handle:
                handle.write(text)
        except OSError as exc:
            print(f"compare_frames: cannot write {args.out}: {exc}", file=sys.stderr)
            return 2
    print(text)

    if "error" in verdict:
        return 2
    return 0 if verdict.get("within_tolerance") else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
