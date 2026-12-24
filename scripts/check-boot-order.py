#!/usr/bin/env python3
"""check-boot-order.py — the first progress line must not be drawn before the display and the fonts exist (#2671).

WHY THIS EXISTS

    On 2026-12-03 the console showed the boot text as solid white blocks, and on some launches the
    whole frame appeared doubled with shifted colours. One cause: `archive_open()` draws
    "Opening archive ..." immediately, and it ran 92 lines before `graphics_init()` and 189 before
    `game_init_draw_load_fonts()`. Glyphs sampled an atlas page that was not resident, and the frames
    went through display state the code had never configured.

    Nothing caught it. `src/main.c` is the PSP entry point and `src/graphics.c` drives the GU, so no
    host suite links either (`make edit-gate` reports them as a coverage gap), and PPSSPP is tolerant
    of exactly the state that breaks the hardware. The fault was only visible on the device.

    So the invariant is asserted mechanically instead: inside `init_more_stuff()`, the display is
    initialised before the archive is opened, the loading-text path refuses to draw an invalid
    font rather than drawing garbage, and — since #2951 fonts load from the archive — the font
    load runs after `archive_open()` (progress lines before it are skipped safely).

CHECKS
    1. `graphics_init()` appears before `archive_open(` in `init_more_stuff()`.
    2. `game_init_draw_load_fonts()` appears after `archive_open(` in the same function
       (#2951 fonts come from `resources/fonts/m6x11plus.ttf` inside the archive).
    3. `graphics_show_loading_text()` guards on the font slot being valid and resident.
    4. `graphics_init()` consumes the pure `display_config_default()` geometry before
       issuing the GU draw-buffer/display setup (#2675).

Exit: 0 ok · 1 a check failed · 2 the source could not be read as expected.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAIN = ROOT / "src" / "main.c"
GRAPHICS = ROOT / "src" / "graphics.c"


def strip_comments(text):
    """Remove // and /* */ comments: a comment that names a call is not a call (#2671 tripped this)."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def init_more_stuff(text):
    """The body of init_more_stuff(), or None when the function moved or was renamed."""
    start = text.find("bool init_more_stuff(")
    if start < 0:
        return None
    # The function ends at the first line that is exactly "}" after the opening brace.
    end = re.search(r"\n\}\n", text[start:])
    if not end:
        return None
    return text[start:start + end.start()]


def graphics_init_body(text):
    """The body of graphics_init(), or None when it moved or was renamed."""
    start = text.find("void graphics_init()")
    if start < 0:
        return None
    end = re.search(r"\n\}\n", text[start:])
    if not end:
        return None
    return text[start:start + end.start()]


def first_offset(body, needle):
    i = body.find(needle)
    return i if i >= 0 else -1


def main():
    try:
        text = strip_comments(MAIN.read_text(encoding="utf-8"))
        graphics = strip_comments(GRAPHICS.read_text(encoding="utf-8"))
    except OSError as exc:
        print(f"check-boot-order: cannot read sources ({exc})")
        return 2

    body = init_more_stuff(text)
    if body is None:
        print("check-boot-order: init_more_stuff() not found — update this check with it")
        return 2

    failures = []
    archive = first_offset(body, "archive_open(")
    if archive < 0:
        print("check-boot-order: init_more_stuff() no longer opens the archive — update this check")
        return 2

    gfx = first_offset(body, "graphics_init();")
    if gfx < 0:
        failures.append("graphics_init(); is not called in init_more_stuff() — the display buffer would be unconfigured")
    elif gfx > archive:
        failures.append("graphics_init(); runs AFTER archive_open(), which draws the first progress line")
    else:
        print("  ok   graphics_init(); before archive_open()")

    fonts = first_offset(body, "game_init_draw_load_fonts();")
    if fonts < 0:
        failures.append("game_init_draw_load_fonts(); is not called in init_more_stuff() — fonts would never load")
    elif fonts < archive:
        failures.append(
            "game_init_draw_load_fonts(); runs BEFORE archive_open(), but #2951 fonts load from the archive "
            "— move it after archive_open()")
    else:
        print("  ok   game_init_draw_load_fonts(); after archive_open()")

    if not re.search(
        r"graphics_show_loading_text\(int font_tex.*?\n(?:.|\n)*?!g_fonts\[font_tex\]\.in_use",
        graphics,
    ):
        failures.append(
            "graphics_show_loading_text() does not guard on the font being resident — an invalid "
            "font draws garbage glyphs instead of nothing (#2671)")
    else:
        print("  ok   graphics_show_loading_text() guards on a resident font")

    gbody = graphics_init_body(graphics)
    if gbody is None:
        print("check-boot-order: graphics_init() not found — update this check with it")
        return 2
    cfg_call = first_offset(gbody, "display_config_default()")
    draw_call = first_offset(gbody, "sceGuDrawBuffer(")
    disp_call = first_offset(gbody, "sceGuDisplay(GU_TRUE)")
    if cfg_call < 0:
        failures.append(
            "graphics_init() does not read display_config_default() — the display geometry is "
            "inline again and no host suite can judge it (#2675)")
    elif draw_call < 0 or cfg_call > draw_call:
        failures.append(
            "graphics_init() reads display_config_default() after sceGuDrawBuffer — the display "
            "must be configured before anything draws (#2675)")
    elif disp_call < 0 or cfg_call > disp_call:
        failures.append(
            "graphics_init() reads display_config_default() after sceGuDisplay(GU_TRUE) — the "
            "display must be configured before anything draws (#2675)")
    else:
        print("  ok   graphics_init() configures the display from display_config_default() before drawing")

    for call in (
        "sceGuDrawBuffer(dc.pixel_format, g_frame_buffer_0, dc.stride)",
        "sceGuDispBuffer(dc.screen_width, dc.screen_height, g_frame_buffer_1, dc.stride)",
        "sceGuOffset(dc.offset_x, dc.offset_y)",
        "sceGuViewport(dc.viewport_cx, dc.viewport_cy, dc.screen_width, dc.screen_height)",
        "sceGuScissor(dc.scissor_x, dc.scissor_y, dc.scissor_w, dc.scissor_h)",
        "sceGumOrtho(dc.ortho_left, dc.ortho_right, dc.ortho_top, dc.ortho_bottom, -1, 1)",
    ):
        if call not in gbody:
            failures.append(
                "graphics_init() no longer applies the pure display configuration via %s (#2675)"
                % call)

    if failures:
        print("\ncheck-boot-order: FAILED")
        for f in failures:
            print(f"  · {f}")
        return 1
    print("boot order: display before archive, fonts from archive after open, loading text guarded")
    return 0


if __name__ == "__main__":
    sys.exit(main())
