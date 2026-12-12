---
type: change
status: active
area: project
tags: [chg, docs, sidebar, palette]
created: 2026-09-21
---

# CHG-1717-sidebar-pills-teal

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

#1673 reported the sidebar widgets drawing blank/grey/white. Triaged against `github/main @ f18f8788`,
the symptom does not reproduce: an instrumented `RENDER_TEST` ingame capture resolves all 11 overlay
elements visible with valid texture handles, and the frames carry textured panels with borders plus
spec-coloured values. What survived triage was a narrower mismatch, filed as #1717: the pills and
buttons render in the port's dark-teal theme, while `docs/design/specs/sidebar.md` §4 records the
**reference's** colours — chips pill `#0066ee`, mult pill `#ef233c`, Run Info `#ef233c`, Options
`#F08A00`. The generator and the baked PNGs are self-consistent teal, so this is theme-vs-spec drift,
not a loading bug.

#1717 asked for one of two decisions and forbade a piecemeal third:

1. re-theme the sidebar assets toward the reference colours, or
2. update the spec to the theme the port ships.

## Approach

**Decision: (2).** The spec now describes what the tree draws, and the reference hexes are kept in a
`Reference (not shipped)` column so the original intent is not lost.

Why not (1): the sidebar's chrome is not four assets with their own palette — every panel, pill,
tile and button is a PNG from `tools/generate_ui_assets.py`, whose palette (`DARK_TEAL`,
`MID_TEAL`, `LIGHT_TEAL`, `DARK_PANEL`, `ACCENT_TEAL`, and the mult block's maroon pair) is one
theme shared with the shop panels, `rounded_rect` and the rest of `assets/generated/ui/**`. Colouring
only the sidebar's pills and buttons to reference blue/red/orange would leave a saturated component
sitting inside a teal UI — the piecemeal fix the issue rules out — and doing it *consistently* is a
re-theme of the whole generated set plus every golden that draws one of its assets. That is a
different, much larger change with no issue behind it.

What the tree actually ships (measured, not inferred):

| Asset | Fill | Border |
|-------|------|--------|
| `block_chips_52x31.png` (chips pill) | `#1a2a28` (26,42,40) | `#374e4c` |
| `block_mult_52x31.png` (mult pill) | `#231919` (35,25,25) | `#643c3c` |
| `tile_*.png` (four stats + wallet) | `#1a2a28` | `#374e4c`, 2px top accent `#2a6c60` |
| `btn_run_info_28x43.png` | `#1a2a28` | `#374e4c` |
| `btn_options_28x43.png` | `#1a2a28` | `#374e4c` — **byte-identical to Run Info** |
| `sidebar_bg.png` | `#121e1c` (18,30,28) | right edge `#374e4c` |
| `score_value_box_62x17.png` (zone 2) | `#1f3230` (31,50,48) | `#334947` |

The golden frames agree with the assets after the manifest's `4444` quantisation (each channel keeps
its high nibble): sampled inside `ingame_frame_120.png` / `blinds_frame_120.png`, the chips pill is
`#172727` and the mult pill `#221111`, the sidebar background `#111111` — i.e. `DARK_TEAL`, the
maroon pair and `DARK_PANEL` respectively, with no blue/red/orange pixel anywhere in the component.

Files changed:

- `docs/design/specs/sidebar.md` — §1 diagram hexes, §2 zones (2, 3, 4 and the stake glyph),
  §4 rewritten as the shipped palette with a reference column and the decision recorded, §6 marked as
  the reference's overlay set (it is not what the walk writes — the chips/mult values are at x=23 /
  x=83, y=137), §7 rewritten (it named `assets/generated/svg/sidebar_ingame.svg` as the baked source;
  the real source is `assets/generated/ui/sidebar/sidebar_bg.png` via `tools/generate_ui_assets.py`,
  and the widgets are separate overlay PNGs), and the duplicate `## 7` heading renumbered to §8.
- `docs/visual-style-guide.md` §2 — the colour system listed three `src/`-only sources while the
  generated chrome carries a palette of its own; the generator is now named as that second source.

No asset, source or golden file changed, so nothing needed re-recording.

## Verification

- `make test` — **PASSED** (`rc=0`, `All suites passed`) on the tree merged with `github/main`. On the
  branch as first cut it was red on `check-golden-fixtures` **only**, and that was main's, not this
  change's: `FAIL ingame: sha256 aa2903307669… does not match the record's 56a4b0347264…`. Control
  arm, not a guess — a detached worktree at pristine `github/main @ 5cbd523d` reproduced the identical
  pair (`<local>/tmp/psp-ctl-1717`), while `git status` here listed only the documents this record changes, so
  no golden file had moved. That was #1719, fixed and merged mid-landing (`d38c36db`, PR #1725); the
  merged tree is green, so the claim here is the rc=0 run, not the attribution story.
- `bash scripts/pre-merge-check.sh` — **red on main's own condition, not this change's**, and the two
  runs were captured separately (`<local>/tmp/premerge1717.log` is the full-output one):
  - step 0d fails twice, and both reproduce in the pristine control worktree at `github/main @
    5cbd523d`: `check-assets.sh` flags the three tracked doc screenshots (`assets/ingame.png`
    1818×816, `shop.png`, `substage.png`) over the 512×512 GE limit, and `check-asset-pipeline`
    cannot find `docs/texture_pipeline.md` (archived by #1700 while the checker kept the old path).
    Both are filed as **#1723**, which is on the board and already running.
  - step 2 failed on #1719's golden pair at the time of those runs; that is fixed now (above).
  - Passing in the captured windows: step 0 (`check-chg-record.sh`), 0b (`check-context.sh`), 0e
    (DISC_ID guard), and 2b (memory budget, 13369 KB free of 11776 KB). The clean-build and dev-build
    steps (1–1d) are outside the captured window, so this record does not claim them; a diff of three
    `.md` files cannot reach them.
- `bash scripts/check-chg-record.sh` and `python3 scripts/check-doc-index.py` — re-run **on the merged
  tree** after `git merge github/main` (which brought #1676's C change and #1719's golden fix in),
  both still PASS.
- Every "shipped" value in §4 was read off the asset bytes (`PIL` counter over each PNG in
  `assets/generated/ui/sidebar/`) rather than copied from the old table, and the frame numbers above
  are pixel probes of the committed goldens — the two agree through `4444`, which is the strongest
  check available without an emulator run. `btn_run_info_28x43.png` and `btn_options_28x43.png` were
  compared by md5 (`c66bed81a332d46d5c291ca070f05a82`, identical) rather than by eye.
- **Not verified:** no PPSSPP capture was taken. The change is documentation-only, so the frames are
  unchanged by construction and the goldens were not re-recorded. A frame rendering the reference
  colours somewhere in the sidebar would falsify §4 — the probes above say it does not in the four
  screens that draw the component.

## Follow-ups

- §6's coordinate table still carries the reference's overlay set; only the pills' contradiction was
  annotated. Reconciling every row against `ui_update_sidebar_data()` is its own change.
- The two nav buttons being the same texture (Run Info/Options indistinguishable except by label) is
  an element-identity question, not a theme one; if the owner wants them distinguishable, that is a
  generator change with its own issue.
- `COLOR_SIDEBAR_CHIPS_BG` / `COLOR_SIDEBAR_MULT_BG` (`src/colors.h:152-153`) are unused, and their
  values are swapped for their names (chips evaluates to a dark red, mult to a dark blue). Dead
  constants outside the sidebar's draw path; noted, not fixed here.

## Context sync

- [x] No — change is internal to the specs and the style guide; no `docs/project/*`, architecture or
  workflow context moved.

## See Also

- [[docs/design/specs/sidebar|Sidebar spec]]
- [[docs/changes/CHG-1642-sidebar-stake-chip|CHG-1642 — stake sprite in the score capsule]]
- [[docs/changes/CHG-1666-sidebar-blind-badge-dead-path|CHG-1666 — sidebar blind badge]]
