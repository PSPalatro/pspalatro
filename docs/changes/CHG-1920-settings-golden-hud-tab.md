# CHG-1920-settings-golden-hud-tab

| Field | Value |
|-------|-------|
| Created | 2026-09-28 |
| Last updated | 2026-09-28 |
| Owner | build agent |

## Context

The `settings` golden (`RENDER_TEST_SCREEN=6`) failed with a settings tab
labelled **Hud** where current `main` renders **Audio**. Raw difference 4,442 px;
4,403 over tolerance.

## The label was renamed and the golden was never re-recorded

Thresholding the tab strip (x=170..330, y=48..64) to make the glyphs
unambiguous and reading it:

| frame | tab labels, left to right |
|---|---|
| committed golden | Game · Video · Graphics · **Hud** |
| current capture | Game · Video · Graphics · **Audio** |

`src/ui/ui_settings.c:46`:

```c
static const char *g_tab_names[4] = {"Game", "Video", "Graphics", "Audio"};
```

`"Hud"` appears nowhere in the current source (`grep -rn '"Hud"' src/` is empty),
and no `'Hud'`/`"Hud"` tab label exists anywhere in the reference `game.love` Lua.
The golden was recording a label the game does not have.

## Determinism established first

| Comparison | pixels |
|---|---|
| capture A vs capture B | **0** |
| capture A vs committed golden | 4,442 |
| capture B vs committed golden | 4,442 |

Bit-identical, so this is staleness, not flakiness.

## The previously reported 30,319 px was wrong

An earlier note on this screen put the figure at ~30,319 px. That came from a
build tree that could not compile. Stale generated carrays under `build/generated/`
(`tex_btn_options_36x43.c`, then `tex_btn_run_info_36x43.c`) each failed the
texture-manifest step with:

```
ERROR: tex_btn_run_info_36x43.c is not in assets/manifest.json (orphan carray)
make[1]: *** [build/generated/tex_manifest.c] Error 1
```

so no frame was ever produced and the figure came from a partial artifact. After
`rm -rf build/generated` the screen runs and the true difference is 4,442 px.

**The real number is 4,442** — substantially smaller than previously recorded.
Deleting the orphan files one at a time does not help; each build surfaces the
next one. Clear the directory.

## Shape of the diff

Not a fade, and not a full-frame wash:

| | mean luma | non-black % | corner (5,5) |
|---|---|---|---|
| golden | 58.2 | 100.0 | (79,26,24) |
| capture | 54.8 | 100.0 | (79,26,24) |

The corners are byte-identical. The difference is confined to rows 51-61, the
tab-label row:

```
bright-pixel count in band (y=45..70)   golden: 2101   capture: 770
```

The golden carries light-grey `(136,136,136)` where the capture has panel
background teal `(43,59,65)`. A horizontal-shift cross-correlation was run first
and returned shift 0 on 11 of 16 rows, which ruled out a layout move; reading
the strip then showed it is a *different word*, not a displaced one.

## Not the same cause as #1915 (`runinfo`)

`runinfo` was 25,388 px of sidebar drift. `settings` is a separate cause: it
does not draw the sidebar at all. The sidebar is drawn only by
`src/draw_gameplay.c`, and `src/ui/ui_settings.c` references no sidebar code. The
two were therefore diagnosed independently rather than batched as one
"sidebar moved" fix.

## Verification

- Re-record: `1 recorded of 1 · 0 rejected · 0 could not run`, EXIT=0.
- Re-test: **GOLDEN PASS [settings], `pixels_over_tolerance: 0`**, EXIT=0.
- Three golden files only. **No code changed, because no code was wrong** — the
  current label matches the reference.

## Note: the golden itself landed via a sibling lane

While this work was in flight, another lane landed a bulk re-record of the whole
golden set. The `settings` frame it produced is **byte-identical** to the one
recorded here:

```
main settings sha : 5fe5049b4b1b1b85cf1a6547
this work's sha   : 5fe5049b4b1b1b85cf1a6547
```

Two independent recordings of a screen that had been mislabeled for months
produced the same bytes, which is a stronger determinism result than the
two-capture check above. The re-recorded `settings_frame_120.raw` and the
`golden.json` entry are therefore already on `main` and are **not** part of this
commit — only this record and its INDEX row are.

What this record still adds is the diagnosis: the "Hud" label, and the fact that
the previously reported **30,319 px** for this screen was wrong by roughly 7x
because the run never produced a frame.
