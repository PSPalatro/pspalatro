#!/usr/bin/env python3
"""Generate the card-system architecture diagrams as self-contained SVG.

python3 tools/diagrams/card_system.py [outdir]

Why generated rather than hand-drawn: the three diagrams below are the map of a
system that moves, and every box cites the file:line it is describing. A diagram
whose citations drift is worse than no diagram, so this script is the source and
the SVGs are its output -- the same principle the repo applies to STATUS.md and
to the animation-coverage verdict.

Diagrams:
  1_card_lifecycle   the state machine: deck -> hand -> selected -> scored/
                     discarded, with the automated-event coroutines that drive
                     the movement and the no_input window marked
  2_hand_input_map   every button in the hand zone, and where the edges leave
  3_positioning      the two positioning systems and the seam between them

No third-party dependencies: SVG is written directly, so it renders anywhere
and diff-reads as text.
"""

import os
import re
import sys

# ── palette (matches the repo's doc style closely enough) ────────────────────
INK = "#1f2933"
MUTED = "#6b7785"
LINE = "#9aa5b1"
BG = "#ffffff"
STATE = "#e6f0ff"
EDGE = "#4c6ef5"
EVENT = "#fff3bf"
WARN = "#ffe3e3"
NOTE = "#f1f3f5"
NOTE_INK = "#52606d"


# ── citation resolution ──────────────────────────────────────────────────────
# A hardcoded `file:line` is a citation waiting to be wrong. Measured on this very
# diagram: the first draft cited `draw_card()` at src/card_render.c:59 — it is at
# :234. `docs/card_rendering.md` cites the same number. `check-doc-index.py`'s rule
# only asserts the line falls INSIDE the file, so a citation pointing at the wrong
# line in the right file passes the gate.
#
# So every citation here is resolved by searching for the symbol at generation time.
# `cite("src/game.c", "game_set_card_hand_positions")` -> "src/game.c:158".
_CITE_CACHE = {}


def cite(path, pattern, label=None):
    """Resolve `file:line` by locating `pattern` in `path` now."""
    key = (path, pattern)
    if key not in _CITE_CACHE:
        try:
            with open(path, encoding="utf-8", errors="replace") as fh:
                for n, ln in enumerate(fh, 1):
                    if re.search(pattern, ln):
                        _CITE_CACHE[key] = n
                        break
                else:
                    _CITE_CACHE[key] = None  # pattern not found
        except OSError:
            _CITE_CACHE[key] = None
    n = _CITE_CACHE[key]
    if n is None:
        return f"{path}:? (pattern not found: {pattern})"
    return f"{path}:{n}"


def esc(s):
    return (s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;"))


def text(x, y, s, size=13, fill=INK, anchor="start", weight="normal", style="normal"):
    return (f'<text x="{x}" y="{y}" font-family="ui-monospace, Menlo, Consolas, monospace" '
            f'font-size="{size}" fill="{fill}" text-anchor="{anchor}" '
            f'font-weight="{weight}" font-style="{style}">{esc(s)}</text>')


def box(x, y, w, h, label, fill=STATE, stroke=INK, dash=None, size=13, weight="bold"):
    d = f' stroke-dasharray="{dash}"' if dash else ""
    return (f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="4" fill="{fill}" '
            f'stroke="{stroke}" stroke-width="1.2"{d}/>'
            + text(x + w / 2, y + h / 2 + 4, label, size, anchor="middle", weight=weight))


def arrow(x1, y1, x2, y2, label=None, colour=EDGE, dash=None, lx=None, ly=None, size=11):
    d = f' stroke-dasharray="{dash}"' if dash else ""
    out = (f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="{colour}" '
           f'stroke-width="1.4" marker-end="url(#ah)"{d}/>')
    if label:
        mx = lx if lx is not None else (x1 + x2) / 2
        my = ly if ly is not None else (y1 + y2) / 2 - 5
        out += text(mx, my, label, size, fill=colour, anchor="middle")
    return out


def note(x, y, w, lines, title=None):
    """A grey citation block."""
    h = 14 + 15 * len(lines) + (18 if title else 0)
    out = f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="3" fill="{NOTE}" stroke="{LINE}"/>'
    yy = y + 16
    if title:
        out += text(x + 9, yy, title, 11, fill=NOTE_INK, weight="bold")
        yy += 17
    for ln in lines:
        out += text(x + 9, yy, ln, 10.5, fill=NOTE_INK)
        yy += 15
    return out, h


def frame(w, h, title, subtitle):
    return (f'<rect width="{w}" height="{h}" fill="{BG}"/>'
            + text(28, 38, title, 20, weight="bold")
            + text(28, 58, subtitle, 12, fill=MUTED)
            + '<defs><marker id="ah" markerWidth="9" markerHeight="9" refX="7" refY="3" '
              'orient="auto"><path d="M0,0 L0,6 L7,3 z" fill="' + EDGE + '"/></marker></defs>')


# ══════════════════════════════════════════════════════════════════════════════
# 1 — Card lifecycle
# ══════════════════════════════════════════════════════════════════════════════
def diagram_lifecycle():
    W, H = 980, 720
    s = [frame(W, H, "Card lifecycle — deck, hand, scoring, discard",
               "Solid = state. Dashed amber = the automated-event coroutine that moves cards. "
               "Red = the window where player input is ignored.")]

    # states
    s.append(box(60, 170, 130, 54, "FULL_DECK"))
    s.append(box(250, 170, 130, 54, "HAND"))
    s.append(box(250, 300, 130, 54, "SELECTED"))
    s.append(box(450, 300, 150, 54, "PLAYING"))
    s.append(box(660, 300, 150, 54, "SCORED"))
    s.append(box(660, 430, 150, 54, "DISCARDED"))

    # fan layout note under HAND
    s.append(box(250, 110, 130, 40, "fan layout", fill=NOTE, stroke=LINE, size=11, weight="normal"))

    # transitions
    s.append(arrow(190, 197, 250, 197, "DRAW", colour=EVENT, dash="5 3", lx=220, ly=190))
    s.append(arrow(315, 224, 315, 300, "CROSS toggle", lx=315, ly=262))
    s.append(arrow(380, 327, 450, 327, "SQUARE", lx=415, ly=320))
    s.append(arrow(600, 327, 660, 327, "SCORE", colour=EVENT, dash="5 3", lx=630, ly=320))
    s.append(arrow(735, 354, 735, 430, "TRIANGLE", lx=735, ly=400))
    s.append(arrow(660, 457, 600, 457, "redraw", colour=EVENT, dash="5 3", lx=630, ly=450))
    s.append(arrow(735, 224, 735, 300, "SQUARE", colour=EVENT, dash="5 3", lx=735, ly=262))
    s.append(arrow(315, 300, 315, 224, "unselect", lx=360, ly=262))

    # no_input window
    s.append(f'<rect x="430" y="270" width="400" height="110" rx="6" fill="{WARN}" '
             f'stroke="#c92a2a" stroke-dasharray="6 4" fill-opacity="0.45"/>')
    s += [text(440, 288, "no_input = automated_event_run()", 12, fill="#a61e1e", weight="bold")]
    s += [text(440, 305, "input ignored while a coroutine is moving cards", 11, fill="#a61e1e")]
    s += [text(440, 320, "-> QA driver needs ~900-frame IDLEs here", 11, fill="#a61e1e")]

    # the round-end fork
    s.append(box(430, 520, 480, 96, "", fill=NOTE, stroke=LINE))
    s += [text(442, 540, "ROUND END — events_score_phase_end_round()", 12, weight="bold")]
    s += [text(442, 560, "score >= blind, ante 8 + boss  ->  AUTOMATED_EVENT_GOTO_WON_END (22)", 11)]
    s += [text(442, 577, "score >= blind, otherwise      ->  AUTOMATED_EVENT_CASH_OUT (5)", 11)]
    s += [text(442, 594, "score < blind, hands left     ->  AUTOMATED_EVENT_DRAW (4)", 11)]
    s += [text(442, 611, "score < blind, no hands       ->  GAME_SUBSTAGE_INGAME_LOST_END", 11)]
    s.append(arrow(735, 484, 735, 520, None, colour=LINE))

    n, _ = note(60, 520, 380, [
        "hand_layout_fan_slot()            " + cite("src/hand_layout.c", "struct HandFanSlot hand_layout_fan_slot"),
        "  hand fan — clamped spread + parabola (#2473)",
        "game_input_update_hand_select()  " + cite("src/input/input_game.c", "void game_input_update_hand_select"),
        "SQUARE play                       " + cite("src/input/input_game.c", "INPUT_BUTTON_SQUARE"),
        "TRIANGLE discard                  " + cite("src/input/input_game.c", r"released\(INPUT_BUTTON_TRIANGLE\)"),
        "draw_card() entry point           " + cite("src/card_render.c", "void draw_card"),
        "round-end decision                " + cite("src/events_score.c", "events_score_phase_end_round"),
    ], title="citations")
    s.append(n)
    return f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" ' \
           f'viewBox="0 0 {W} {H}">{"".join(s)}</svg>'


# ══════════════════════════════════════════════════════════════════════════════
# 2 — Hand-zone input map
# ══════════════════════════════════════════════════════════════════════════════
def diagram_input_map():
    W, H = 1000, 780
    s = [frame(W, H, "Hand zone — input map",
               "INPUT_FOCUSED_ZONE_HAND. The cursor is ui_anim.highlighted_item, an INDEX. "
               "Every edge leaves the hand.")]

    s.append(box(370, 90, 260, 46, "INPUT_FOCUSED_ZONE_HAND", fill=EDGE, stroke=EDGE))
    s.append(text(500, 152, "cursor = ui_anim.highlighted_item  (index, not a node)",
                  11, fill=MUTED, anchor="middle"))

    rows = [
        ("LEFT / RIGHT", "input_nav_swap_card(&highlighted_item, card_count, ±1)",
         "highlight an adjacent card; white flash via white_factor 1.0->0.0 over 20f"),
        ("CROSS", "press arms, release toggles selected",
         "cap 5 cards (selected_cards_count < 5); forced_selection blocks unselect"),
        ("SQUARE", "play the selected hand",
         "guard: selected_count > 0 && current_hands > 0, then SCORE coroutine"),
        ("TRIANGLE", "discard the selected cards",
         "guard: selected_count > 0 && current_discards > 0"),
        ("L-trigger", "peek the deck (DECK_INFO)",
         "ingame_peek_deck_via_l_trigger() — PICK_HAND only"),
        ("START", "pause overlay", "game_input.c:81"),
        ("SELECT", "run info", "game_input.c:111"),
    ]
    y = 200
    for btn, action, detail in rows:
        s.append(box(60, y, 150, 44, btn, fill=STATE))
        s.append(arrow(210, y + 22, 300, y + 22, None, colour=LINE))
        s.append(text(310, y + 18, action, 12, weight="bold"))
        s.append(text(310, y + 34, detail, 10.5, fill=MUTED))
        y += 62

    # edges
    s.append(box(700, 200, 240, 44, "rightmost -> DECK", fill=EVENT, stroke="#b58900"))
    s.append(box(700, 262, 240, 44, "leftmost  -> RUN_INFO", fill=EVENT, stroke="#b58900"))
    s.append(text(820, 264, "", 10))
    s += [text(820, 285, "input_game.c:190, :204", 10, fill=MUTED, anchor="middle")]
    s += [text(700, 330, "#2043 removed the HAND_VISIBLE_LIMIT scroll window —", 11, weight="bold")]
    s += [text(700, 346, "the reference has no viewport ('scroll' appears in 0", 11)]
    s += [text(700, 362, "of the 46 Lua files), so an edge press leaves the hand.", 11)]

    n, _ = note(700, 400, 240, [
        "hand select   " + cite("src/input/input_game.c", "void game_input_update_hand_select"),
        "SQUARE play   " + cite("src/input/input_game.c", "INPUT_BUTTON_SQUARE"),
        "TRIANGLE      " + cite("src/input/input_game.c", r"released\(INPUT_BUTTON_TRIANGLE\)"),
        "L peek        " + cite("src/input/input_game.c", "ingame_peek_deck_via_l_trigger"),
        "no_input      " + cite("src/game_loop.c", "no_input"),
        "nav swap      " + cite("src/input_nav.c", "input_nav_swap_card"),
        "zone enum     " + cite("src/game_types.h", "INPUT_FOCUSED_ZONE_HAND"),
    ], title="citations")
    s.append(n)

    # button legend bottom
    s.append(box(60, 660, 880, 62, "", fill=NOTE, stroke=LINE))
    s += [text(74, 682, "QUIT WINDOW", 11, fill=NOTE_INK, weight="bold")]
    s += [text(74, 700, "while any automated event runs, game_loop sets no_input and every",
               11, fill=NOTE_INK)]
    s += [text(74, 716, "press above is dropped — this is why the QA driver idles ~900 frames.",
               11, fill=NOTE_INK)]

    return f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" ' \
           f'viewBox="0 0 {W} {H}">{"".join(s)}</svg>'


# ══════════════════════════════════════════════════════════════════════════════
# 3 — Two positioning systems and the seam
# ══════════════════════════════════════════════════════════════════════════════
def diagram_positioning():
    W, H = 1000, 760
    s = [frame(W, H, "Two positioning systems, and the seam",
               "Everything on the playfield is placed by exactly one of these. "
               "The seam is where a UI-tree node's position is read as layout data by direct drawing.")]

    # left: direct
    s.append(box(50, 120, 420, 300, "", fill=STATE, stroke=INK))
    s += [text(62, 142, "A — DIRECT draw.x / final_x, final_y", 13, weight="bold")]
    s += [text(62, 162, "src/game.c, src/game_items.c", 10.5, fill=MUTED)]
    for i, ln in enumerate([
        "hand_layout_fan_slot()          " + cite("src/hand_layout.c", "struct HandFanSlot hand_layout_fan_slot"),
        "  hand fan — clamped spread + parabola (#2473)",
        "played-hand positions           " + cite("src/game.c", "void game_set_card_played_hand_final_position"),
        "hand y (deal/lift offset)       " + cite("src/game.c", "void game_set_hand_y"),
        "floating oscillation            " + cite("src/idle_motion.c", "void game_draw_idle_motion"),
        "",
        "entry  draw_card()              " + cite("src/card_render.c", "void draw_card"),
        "face   game_draw_card_frame()   " + cite("src/draw_gameplay.c", "void game_draw_card_frame"),
        "overlays after                  " + cite("src/card_render.c", "card_draw_overlays"),
    ]):
        s.append(text(62, 188 + i * 17, ln, 11,
                      fill=MUTED if ln.startswith(" ") else INK))

    # right: UI tree
    s.append(box(550, 120, 400, 300, "", fill=EVENT, stroke="#b58900"))
    s += [text(562, 142, "B — UI TREE (UINode / UI_IMAGE)", 13, weight="bold")]
    s += [text(562, 162, "src/ui/ — ui_layout() + ui_draw() walk", 10.5, fill=MUTED)]
    for i, ln in enumerate([
        "ui_zstack / ui_button / ui_image()",
        "ui_layout()                   " + cite("src/ui/ui.c", "void ui_layout"),
        "focus discovery               " + cite("src/ui/ui.c", "void ui_build_focus_list"),
        "tree walk draw                " + cite("src/ui/ui.c", "void ui_draw"),
        "procedural fallback           " + cite("src/ui/ui_card.c", "void ui_draw_card"),
        "",
        "owns: shop items, vouchers, boosters,",
        "      joker slots (ids 200-204),",
        "      consumable slots (205-206),",
        "      deck pile, all menus & overlays",
        "      procedural fallback ui/ui_card.c",
    ]):
        s.append(text(562, 188 + i * 17, ln, 11,
                      fill=MUTED if ln.startswith(" ") else INK))

    # the seam
    s.append(box(250, 460, 500, 120, "", fill=WARN, stroke="#c92a2a"))
    s += [text(262, 482, "THE SEAM — game_draw_item_cards()", 13, weight="bold", fill="#a61e1e")]
    s += [text(262, 503, "The ingame playfield draws jokers and consumables DIRECTLY, but reads",
               11, fill="#a61e1e")]
    s += [text(262, 520, "their positions from the UI-tree nodes as layout data. So a change to",
               11, fill="#a61e1e")]
    s += [text(262, 537, "ui_layout() moves cards that are not drawn by ui_draw().",
               11, fill="#a61e1e")]
    s += [text(262, 558, "docs/card_rendering.md §7 says so explicitly; nothing enforces it.",
               10.5, fill="#a61e1e", style="italic")]
    s.append(arrow(450, 420, 450, 460, None, colour="#c92a2a"))
    s.append(arrow(750, 420, 650, 460, None, colour="#c92a2a"))

    n, _ = note(50, 460, 190, [
        "card_rendering.md",
        "  §2 positioning",
        "  §3 textures",
        "  §4 draw calls",
        "  §6 animation",
        "  §7 UI tree",
        "  §8 file index",
    ], title="read first")
    s.append(n)

    n2, _ = note(760, 460, 190, [
        "ARCHITECTURE.md",
        "  §3 file layout",
        "  §9 UI tree",
        "  §8 input zones",
    ], title="read first")
    s.append(n2)

    return f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" ' \
           f'viewBox="0 0 {W} {H}">{"".join(s)}</svg>'


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "docs/architecture/diagrams"
    os.makedirs(outdir, exist_ok=True)
    files = [
        ("1_card_lifecycle.svg", diagram_lifecycle()),
        ("2_hand_input_map.svg", diagram_input_map()),
        ("3_positioning_seam.svg", diagram_positioning()),
    ]
    for name, svg in files:
        path = os.path.join(outdir, name)
        with open(path, "w", encoding="utf-8") as fh:
            fh.write(svg)
        print(f"wrote {path} ({len(svg):,} B)")
    print(f"\nopen {outdir}/1_card_lifecycle.svg to start")


if __name__ == "__main__":
    main()
