#!/usr/bin/env python3
"""Flag COLOR_* constants whose prose names a hue their packed value does not render.

This repo packs colours as ABGR (0xAABBGGRR) — `graphics_make_color()` in
src/graphics.c and the header of src/colors.h both say so. A constant written in
RGB order renders with its red and blue bytes swapped, and the tell is the one
docs/audit/COMPONENTS-643.md recorded: prose in the name or comment that the
value does not satisfy.

The check exists because that defect is invisible in review — the constant reads
correctly and the comment describes the intent, so nothing looks wrong until
someone measures the rendered pixel. #1643 is the instance that survived a
re-record of its screen.

Usage:
    python3 tools/check_color_order.py [colors.h] [--baseline FILE] [--selftest]

Exit: 0 clean (or only baselined findings), 1 a NEW contradiction, 2 could not run.
"""
import re
import sys

# Hue word -> the channels that must dominate for the value to implement it.
# Words that say nothing about hue ("dark", "dim", "muted", "slate") are absent
# on purpose: this check is about byte order, not about taste.
HUES = {
    "red": ("r",),
    "green": ("g",),
    "blue": ("b",),
    "yellow": ("r", "g"),
    "orange": ("r", "g"),
    "gold": ("r", "g"),
    "amber": ("r", "g"),
    "brown": ("r",),
    "teal": ("g", "b"),
    "cyan": ("g", "b"),
    "purple": ("r", "b"),
    "magenta": ("r", "b"),
    "pink": ("r",),
}

DEFINE = re.compile(r"^#define\s+(COLOR_[A-Z0-9_]+)\s+0x([0-9A-Fa-f]{8})u?\s*(?://(.*))?$")

# A channel counts as dominant at >= 60% of the maximum, i.e. what a viewer
# would name the colour. A three-channel grey therefore names no hue.
DOMINANCE = 0.6


def rendered(word):
    v = int(word, 16)
    return {"r": v & 0xFF, "g": (v >> 8) & 0xFF, "b": (v >> 16) & 0xFF}


def dominant(rgb):
    hi = max(rgb.values())
    if hi == 0:
        return set()
    return {ch for ch, val in rgb.items() if val >= hi * DOMINANCE}


def scan(text):
    """Yield (lineno, name, word, rgb, hue) for every constant whose prose lies."""
    for lineno, line in enumerate(text.splitlines(), 1):
        m = DEFINE.match(line.strip())
        if not m:
            continue
        name, word, comment = m.group(1), m.group(2), (m.group(3) or "")
        prose = f"{name} {comment}".lower()
        hues = [h for h in HUES if re.search(rf"\b{h}\b", prose)]
        if not hues:
            continue
        rgb = rendered(word)
        dom = dominant(rgb)
        for hue in hues:
            if not set(HUES[hue]) & dom:
                yield (lineno, name, word, rgb, hue)
                break


def load_baseline(path):
    """Accepted contradictions: one `NAME  # reason` per line."""
    try:
        with open(path) as fh:
            out = {}
            for line in fh:
                line = line.split("#", 1)[0].strip()
                if line:
                    out[line.split()[0]] = line
            return out
    except OSError:
        return {}


def selftest():
    """Prove the check bites, and that it does not bite on correct constants."""
    good = "\n".join(
        [
            "#define COLOR_OK_RED 0xFF0000FFu    // Red",  # renders rgb(255,0,0)
            "#define COLOR_OK_BLUE 0xFFFF0000u   // Blue",  # renders rgb(0,0,255)
            "#define COLOR_OK_GREY 0xFF888888u   // Grey",  # no hue named
            "#define COLOR_OK_HEX 0xFF2424D4u    // brick red (#D42424)",  # hex comment
        ]
    )
    bad = '#define COLOR_BAD 0xFFAA8844u  // Brown/orange'
    found = list(scan(good + "\n" + bad))
    if len(found) != 1 or found[0][1] != "COLOR_BAD":
        print(f"selftest FAILED: expected exactly COLOR_BAD, got {[f[1] for f in found]}")
        return 1
    if list(scan(good)):
        print("selftest FAILED: false positive on a correct constant")
        return 1
    print("selftest OK: 1 of 5 constants flagged, and only the transposed one")
    return 0


def main(argv):
    args = [a for a in argv[1:] if not a.startswith("--")]
    flags = [a for a in argv[1:] if a.startswith("--")]
    if "--selftest" in flags:
        return selftest()

    path = args[0] if args else "src/colors.h"
    baseline_path = None
    if "--baseline" in flags:
        i = argv.index("--baseline")
        baseline_path = argv[i + 1] if i + 1 < len(argv) else None

    try:
        text = open(path).read()
    except OSError as exc:
        print(f"check_color_order: cannot read {path}: {exc}", file=sys.stderr)
        return 2

    baseline = load_baseline(baseline_path) if baseline_path else {}
    findings = list(scan(text))
    new = [f for f in findings if f[1] not in baseline]

    print(f"{path}: {len(findings)} contradiction(s), {len(findings) - len(new)} baselined, {len(new)} new")
    for lineno, name, word, rgb, hue in new:
        print(
            f"  NEW  {lineno:>4}  {name} = 0x{word} renders rgb({rgb['r']},{rgb['g']},{rgb['b']})"
            f" but says {hue!r}"
        )
    return 1 if new else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
