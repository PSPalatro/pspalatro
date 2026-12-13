---
type: doc
status: done
area: ui
tags: [tooltip, font, bug]
---

# CHG-2766-tooltips

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

From the running build:

> when navigating to jokers/consumables, we need to be able to read their tooltip explaining their
> ability … numbers never seem to render … the font on tooltip is never very readable, consider
> atari font for small or avoid scaling.

Two separate defects behind the first two:

1. **Numbers never rendered** because the BMFont path of `graphics_draw_text_formatted()` stripped
   the wrong thing. The format codes are **one character** (`#3` + text + `#-`, the grammar the
   atlas path already parses, and the grammar every hint string in `game_data.c` is written in).
   The BMFont branch skipped everything up to the next `#` and then to a `-`, so it ate the text
   *inside* the colour span: `"#3+50#- Chips"` rendered as `" Chips"`. It also dropped `#j`/`#t`
   values entirely, so a joker's computed amount never appeared even when the static text did.
2. **The lines overlapped.** Hint bodies were drawn in the 6×11 body font at a fixed **8 px**
   pitch, so an 11 px line ran 3 px into the next. That is the "never very readable": the text was
   colliding with itself.

## Approach

**The formatter mirrors the parser.** The BMFont branch now consumes one code character, expands
`#j`/`#t` through `game_util_get_joker_hint_value()` / `…_tarot_…`, keeps `##` as a literal `#`,
and treats everything after the code as content — the same grammar as
`graphics_draw_text_formatted()`'s atlas path and as `graphics_get_formatted_text_advance()`, so
centring and drawing agree.

**Hints use the Atari small font at 1.0.** `FONT_ROLE_TINY` (AtariSmall, 7 px line, unsmoothed)
for the body, 6×11 for the title, with a **9 px** pitch. Nothing is scaled, which is what keeps a
7 px bitmap font crisp. Panel heights derive from the same pitch (`HINT_HEIGHT(n)`), so the box
grows with its lines instead of being a fixed guess.

## Tasks

- [x] `src/graphics.c`: BMFont format-code handling (numbers, `#j`/`#t`, `##`)
- [x] `src/draw_hints.c`: Atari body font, 9 px pitch, heights from the pitch, extras aligned
- [x] `docs/changes`: this record

## Verification

- [x] Build passes (`make -j8 EBOOT.PBP`)
- [x] `edit-gate --budget 300` — see the PR
- [ ] Emulator/hardware look — owner: joker and consumable tooltips, numbers present and legible

## Context sync

- [x] No — the hint layout is internal to `draw_hints.c`

## Notes

- **Coverage gap, named**: `edit-gate` reports `src/graphics.c` and `src/draw_hints.c` as linked by
  no host suite (exit 3). No suite applies: both are draw-layer files whose effect — glyphs on a
  framebuffer — is only observable through the emulator, and `graphics.c` needs the GU. The
  formatter's contract is the one the atlas path already implements and the one
  `graphics_get_formatted_text_advance()` measures, which is why the fix is a match rather than a
  new rule. A future `test_text_format` could pin the string transformation if the stripper is
  lifted out as a pure function.

- `draw_deck_info.c` draws its own collection hints with the old 8 px title/line offsets; it is a
  different screen and is not changed here, so it still has the overlap. Worth folding into this
  helper if the collection is reviewed next.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
