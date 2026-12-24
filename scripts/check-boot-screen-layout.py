#!/usr/bin/env python3
"""check-boot-screen-layout.py — the boot screen keeps its margins, and its footer stays inside them (#2739).

WHY THIS EXISTS

    The black boot screen is drawn before the archive opens, so no host suite links
    `src/draw_core.c`'s loading path and PPSSPP renders a layout fault happily. The
    screen is also transient: it is gone a second after launch, which is why nobody
    notices a regression until a screenshot looks wrong.

    The faults this records were both literal-pixel faults, not rendering faults:
    the credit block sat at `SCREEN_WIDTH - 126` / `- 210` with no margin, and the
    progress log started at `x = 0`, so both ran into the screen edge. A later change
    to the URL or the thanks line then pushed the text further out, because nothing
    measured the string.

CHECKS
    1. Margins exist and are not zero: `LOADING_MARGIN_X >= 8`, `LOADING_MARGIN_Y >= 4`.
    2. The log line is drawn at `LOADING_MARGIN_X`, not at a literal `0`.
    3. The log wraps against `LOADING_FOOTER_TOP`, so it cannot paint over the footer.
    4. Footer rows are positioned by `graphics_get_text_advance()` and clamped to
       `LOADING_MARGIN_X`.
    5. The retired literal offsets (`SCREEN_WIDTH - 126`, `- 210`) are gone.
    6. The footer band leaves at least one log row above it on a 272 px screen.
    7. Every footer row fits the usable width at the loading font's ~6.4 px/char
       (a ceiling, not a measurement — the real width is the advance call at runtime).

Exit: 0 ok · 1 a check failed · 2 the source could not be read as expected.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DRAW_CORE = ROOT / "src" / "draw_core.c"
TYPES = ROOT / "src" / "types.h"

# The loading font (FONT_ROLE_BODY at size 1.0) advances ~6.4 px per character; at
# 6.4 px the 448 px usable width holds ~70 characters. Cap at 56 so a row still
# clears the margins with room for a wide glyph run.
MAX_FOOTER_CHARS = 56
# The footer is a footer, not a page: 8 px rows, so 6 rows is 48 px of a 272 px screen.
MAX_FOOTER_ROWS = 6


def fail(msg):
    print(f"  FAIL {msg}")
    return 1


def strip_comments(text):
    """Remove // and /* */ comments: a comment that names a call is not a call (#2671)."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def define(text, name):
    m = re.search(rf"^#define\s+{name}\s+(-?[\d.]+)f?$", text, flags=re.M)
    if not m:
        return None
    return float(m.group(1))


def footer_rows(text):
    """The footer copy, in row order.

    The rows are `#define LOADING_ROW_*` macros so clang-format leaves one string per
    line; the brace-initialised array itself holds only those names. Fall back to a
    literal array if a future edit inlines them again.
    """
    rows = re.findall(r'^#define\s+LOADING_ROW_\w+\s+"((?:[^"\\]|\\.)*)"', text, flags=re.M)
    if rows:
        return rows
    m = re.search(r"LOADING_FOOTER\s*\[\s*\]\s*=\s*\{(.*?)\};", text, flags=re.S)
    if not m:
        return None
    return re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(1))


def main():
    try:
        src = strip_comments(DRAW_CORE.read_text())
        types = TYPES.read_text()
    except OSError as exc:
        print(f"cannot read source: {exc}")
        return 2

    sh = re.search(r"#define\s+SCREEN_HEIGHT\s+(\d+)", types)
    if not sh:
        print("cannot read SCREEN_HEIGHT from src/types.h")
        return 2

    screen_h = int(sh.group(1))
    failures = 0

    mx = define(src, "LOADING_MARGIN_X")
    my = define(src, "LOADING_MARGIN_Y")
    lh = define(src, "LOADING_LINE_H")

    # 1. margins exist and are real
    if mx is None or my is None or lh is None:
        failures += fail("LOADING_MARGIN_X / LOADING_MARGIN_Y / LOADING_LINE_H are not defined")
        mx = mx or 0.0
        my = my or 0.0
        lh = lh or 8.0
    else:
        if mx < 8.0:
            failures += fail(f"LOADING_MARGIN_X is {mx}, below the 8 px floor — text sits on the edge")
        if my < 4.0:
            failures += fail(f"LOADING_MARGIN_Y is {my}, below the 4 px floor — text sits on the edge")

    # 2. the log line is inset
    if not re.search(r"text,\s*LOADING_MARGIN_X,\s*g_loading_text_y", src):
        failures += fail("game_draw_loading_text() does not draw at LOADING_MARGIN_X")

    # 3. the log wraps above the footer band
    if "LOADING_FOOTER_TOP - LOADING_MARGIN_Y" not in src:
        failures += fail("the loading log does not wrap against LOADING_FOOTER_TOP - LOADING_MARGIN_Y")

    # 4. footer x is measured, not a literal, and clamped to the margin
    if "graphics_get_text_advance" not in src:
        failures += fail("the footer does not measure its rows (graphics_get_text_advance)")
    if not re.search(r"if\s*\(x\s*<\s*LOADING_MARGIN_X\)", src):
        failures += fail("the footer does not clamp a measured row to LOADING_MARGIN_X")

    # 5. retired literal offsets
    for literal in ("SCREEN_WIDTH - 126", "SCREEN_WIDTH - 210"):
        if literal in src:
            failures += fail(f"retired hardcoded offset still present: {literal}")

    rows = footer_rows(src)
    if rows is None:
        failures += fail("LOADING_FOOTER[] not found — the credit block moved or was renamed")
        rows = []
    else:
        # 6. the band fits above the bottom margin, leaving one log row clear
        band_top = screen_h - my - len(rows) * lh
        if band_top < my + lh:
            failures += fail(
                f"footer band leaves no room for the log (top {band_top:.0f}px on a {screen_h}px screen)"
            )
        if len(rows) > MAX_FOOTER_ROWS:
            failures += fail(f"footer has {len(rows)} rows, above the {MAX_FOOTER_ROWS}-row budget")

        # 7. each row fits the usable width
        for row in rows:
            if len(row) > MAX_FOOTER_CHARS:
                failures += fail(f"footer row is {len(row)} chars (>{MAX_FOOTER_CHARS}): {row!r}")

    if failures:
        print("boot screen layout: margins or footer band regressed (#2739)")
        return 1
    print("boot screen layout: margins intact, footer inside them")
    return 0


if __name__ == "__main__":
    sys.exit(main())
