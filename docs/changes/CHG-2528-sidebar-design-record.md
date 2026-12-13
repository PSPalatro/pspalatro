---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2528-sidebar-design-record

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-21 |
| Last updated | 2026-10-21 |
| Owner | build agent |

## Context

The sidebar's design was agreed through a wireframe and a series of playtest corrections, but none of it
was written down where the next session could find it: the layout lived in a temp HTML file and the
decisions lived in a conversation.

## Approach

The wireframe is saved to `docs/design/wireframes/sidebar.html` and linked from the sidebar spec, which gains
sections 6.1–6.3: the band rects, the container/element table, and the sampled palette with its RGBA4444 values.

Decisions recorded there: bands keep their rects in every phase; the shop gives band 20 the next-blind preview;
element 4 is an atlas cell rather than a per-blind PNG; and the three palette values that collapse to one
`(32,48,48)` on device are stated as intended, not as a defect.

## Tasks

- [x] Wireframe saved and linked from `docs/design/specs/sidebar.md`
- [x] Band rects, container table and palette table added as sections 6.1–6.3
- [x] Glossary gains sidebar / band / element
- [x] `docs/STATUS.md` regenerated
- [x] `docs/design/wireframes/README.md` — the approval index: what each file shows, what is settled, what still needs a decision, and what is provisional
- [x] §7 corrected against the design as agreed: 32 is **invisible in game**, and the deck is `420,82 56x190`
- [x] All four wireframes saved under `docs/design/wireframes/` (it had passed its bound again)

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification — the wireframe is the verification

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — this *is* the context update
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]

## Follow-on — one shop drawing, and the gaps an audit found

Two things happened after the record above was merged.

**The shop keeps one drawing.** `shop-panel.html` was deleted rather than kept as superseded: it drew the
shop as the whole bottom of the screen, the overlay draws it inside the panel's rect, and two drawings of
one design is how the older rects get copied into code. `shop-overlay.html` is now the only shop artefact.

**An audit for gaps found seven, all of one kind: new sections appended, old ones never retired.** None
was a missing drawing; each was a missing retirement or a number with no owner. Resolved as follows.

| gap | resolution |
|---|---|
| `sidebar.md` had two §6 and two §7 | the design keeps §6/§7; the shipped-build sections became **Appendix A** and **Appendix B** |
| `shop.md` §1, `ingame.md` §5d, `cashout.md` §1 described replaced geometry | each carries a **superseded banner** naming the design section, with the shipped rect kept visible |
| cash-out said both "over the panel" and "a centred 320×230 modal" | it is an **overlay on the panel**, contents = payout breakdown + Continue |
| the `8 / 4 / 2 / 1` gap scale existed in no document | written into §6.1 as the only gap scale; the blind panels' `6 px` became **4** |
| nothing assigned the numbers 1–68 | the **generated rect table** is the registry (lands with #2532); §6/§7 are its prose counterpart, not a second assignment |
| the panel frame had no palette row | added: `#3A4E51` → `(48,64,80)` |
| `shop-overlay.html` claimed the panel was `104,74 316×198` | corrected to `112,82 300×190`; its deck column was `420,78 56×194`, corrected to `420,82 56×190` |

Two findings were left open deliberately, because they are absent rather than contradictory and each is
larger than a table fix: `ingame.md` has no play-zone/hand-zone model, and the panel has no typography or
interaction spec.

## Tasks (follow-on)

- [x] `shop-panel.html` deleted; `wireframes/README.md` records why
- [x] `sidebar.md` reordered: §6 design, §7 regions, §8 agent notes, Appendix A/B
- [x] Gap scale written down; `6 px` → `4 px` in the spec and in both wireframes
- [x] Frame row added to the palette table
- [x] Superseded banners in `shop.md`, `ingame.md`, `cashout.md`
- [x] `shop-overlay.html` panel and deck rects corrected

## Follow-on — fixes from the review of #2535

A two-axis review of the merged change found four things the first pass got wrong, all of them the same
failure one level down: a fix applied where it was noticed, not where the same fact lives.

| finding | fix |
|---|---|
| `shop.md` gained a **second §6** (`State variables` already owned it) while the new banner said "the design is §6" | the overlay section is now **§8**, moved above `See Also`, and the banner cites §8 |
| `sidebar.md` still pointed at "§7" for the baked-vs-runtime split, which had moved to Appendix B | pointer corrected |
| the gap scale claimed "8 / 4 / 2 / 1 and nothing else", but the sidebar's four bands sit 3 px apart | §6.1 now says the 3 is a **remainder** the bands distribute, not a chosen gap — the scale governs chosen gaps |
| `cashout.md` §3 still specified the modal VBOX with a banner only on §1 | §3 carries the banner now |
| deleting `shop-panel.html` removed the only drawing numbered **32–52** | stated in §7: the shop's numbering is unbacked until #2532 renumbers the overlay |

Recorded but not fixed: `sidebar.md` §6.1 gives the bands `x=9, w=90` while the drawing's padding implies
`x=8, w=92`; the drawing's CSS nests three transforms and the two could not be reconciled without opening
it, so the discrepancy is left visible rather than guessed at.

## Follow-on — the in-game zones take turns (21 Oct, third pass)

Grilling the in-game screen produced a correction that invalidated the names the design had been using.

**The action bar and the player's hand are never on screen at once.** Before a play the hand is in the
upper zone and the action bar in the 70 px zone; after a play the action bar goes and the remaining hand
moves down. The old names — "play zone" (53) and "hand zone" (54) — described the contents of a phase
that no longer exists, so **53 is the table and 54 is the dock**.

| decision | resolution |
|---|---|
| zone names | 53 = **table**, 54 = **dock**; added to `GLOSSARY.md` |
| the swap | the dock takes turns; the remaining hand **animates** down, and the movement is the explanation |
| action bar | buttons only, centred, dock height: **Play, Rank, Suit, Discard** — `4×64 + 3×8 = 280` of 300 |
| Rank and Suit | **two buttons**, not the shipped `Rank│Suit` toggle |
| overflow | **one rule, both zones**: fan when it fits, straight scrolling row when not; five fit (`262`), six do not (`316`) |
| scrolling | one card per press, focus follows, the next card half-visible at the edge |
| scoring | input locks until the pass ends; a played hand is ≤5 cards, so it keeps its fan |
| typography | TINY prices and labels, MED card names, BODY shop sign |
| focus | spatial — rows on up/down, items on left/right |
| cash-out fit | five breakdown lines + total; the prompt becomes a **button**, not "Press X" |
| band rects | `x=8, w=92` — the drawing's box model; the table's `9/90` was asserted, never computed |
| the 3 px gaps | 247 inside 256 leaves **9 over three gaps**; the earlier record said 1 px, which was arithmetic done in prose |

Written into `sidebar.md` §6.1/§7.1, `ingame.md` §8, `shop.md` §9, `cashout.md` §8 (`N. Interest` became
`9`, its placeholder number retired), `GLOSSARY.md`, and the wireframe README and drawing labels.

## Follow-on — the bands land in code (21 Oct, fourth pass)

The three passes above settled the design. This one implements it: the panel is rebuilt on the reference's
four bands at 100 px, and the things the design said are now things the suite checks.

| slice | what landed |
|---|---|
| width | `SIDEBAR_W` 118 → 100 **and the play area takes the 18 px**: `CANVAS_X` is derived as `SIDEBAR_X + SIDEBAR_W` (104) and `CANVAS_W` as `SCREEN_WIDTH −` that (376), so content starts where the panel ends. The first pass left the canvas at 122/358 and the 18 px was empty felt — a build where nothing the player sees moved, which the review of #2557 caught. `DECK_PILE_X` is derived from `CANVAS_W` against the deck's 39 px right margin, so the pile stays at screen x=407 and the hand spline (`DECK_PILE_X − HAND_SPLINE_X`) grows from 246 to 264. The joker row, the played-hand spread and the cashout content wrapper all read `CANVAS_X`/`CANVAS_W` and move with them |
| one table | `s_sidebar_bands[]` (§6.1) and `s_sidebar_elements[]` (§6.2) replace the Zone 2/Zone 4 tables **and** the update walk's chain of `if (ud == N)` literal assignments. Every element has one row: key, band, rect. The builder places the art rows from it, the walk stamps the text/fill rows from it |
| clusters | name strip over the sprite row (badge + info box); hand name over one chips × mult row; buttons beside the **2:1:2** grid — hands · discards / money / ante · round. Ten linear rows is what this replaced |
| overflow | `sidebar_overflow()` walks the built tree and judges every *painted* element (painted rect, not assigned field) against its band and the panel. `test_sidebar.c` drives all four phases, then moves one element 4 px out and asserts the check names it |
| removed | xMult leaves the panel (decision 6) and the hand-level node — which never had text — goes with it. `separator_x_16x16` is no longer drawn: element 22 is a glyph |
| art | `sidebar_bg.png` re-baked at 100×272 with the four band rects in §6.3's sampled colours; `assets/manifest.json` and the generated `TEX_GEOM_SIDEBAR_BG_W/H` follow, and `g_sidebar_bg[]` reads the record instead of a literal |

Two defects the first recording found, both fixed before the baseline moved:

- **A fractional text scale garbles a bitmap font.** "Round score" at MED 1.0 overran the 30 px caption
  column, and the 0.85 scale it was replaced with dropped rows: the caption rendered as `RCHTC`. The score
  caption is now two rows ("Round" / "score", TINY 1.0 — what the wireframe's two-line label actually is),
  and every value in the panel is 1.0 or the clean halving 0.5.
- **A field added after its label covers it.** The five value fields were built at the end of the builder,
  so they painted over the counters: the tiles showed empty boxes and only the 2 px of `1/8` that stuck out
  left of its field. Fields are built before the values now; insertion order is the paint order.

Also fixed while in there: the rect stamping was gated on `TEX_GEN_SIDEBAR >= 0`, so a missing texture left
every label at the stack origin while the fallback path's art landed where it belonged. Geometry no longer
depends on which PNG loaded.

### Goldens

**Nine** screens move, and they were all re-recorded on this branch with `make golden-update` (PPSSPP
available, each new anchor verified by a second capture):

| screens | anchor |
|---|---|
| blinds, ingame, shop, cashout | `ce9f3f65` — build `v0.14.2-2042-gce9f3f65` |
| runinfo, booster, booster_hand | `e410ec8a` — build `v0.14.2-2046-ge410ec8a` |
| pause, deck_info | `e69088a3` — build `v0.14.2-2047-ge69088a3` |
| shop, cashout, booster, booster_hand (again) | `194d5901` — build `v0.14.2-2053-g194d5901`, after #2547's panel skeleton merged and started drawing region 32 on those four |

The last row is the merge, not a second defect: #2547 landed on `main` while this branch was in flight and
re-recorded the same four screens for its own reason. Both changes move those frames, so neither parent's
bytes are the merged build's — the four were re-recorded on the merge commit and the other five came out
byte-identical, which is the check that the two changes do not fight over the panel.

The other 16 goldens are untouched and `menu` matched throughout.

Finding them took three passes, and each pass exposed the same weakness in the scoping: it can only see what
the per-screen `sources` map declares.

- the first four are the ones `golden.json` names `src/ui/sidebar.c` on, and only `blinds/ingame/shop/cashout`
  were compared — the scoped run diffed a tree whose sidebar commit was not yet made, so it read "no declared
  source changed" and fell back to its five-screen core set;
- the full sweep the merge gate runs (widened by `src/draw_core.c`, which is on its shared-infra deny-list)
  then found `runinfo`, `booster` and `booster_hand` — all three declare `sidebar.c` and all three had been
  missed by that scope;
- a second full sweep found `pause` and `deck_info`, whose `sources` lists did **not** name `sidebar.c` even
  though both draw it (pause is the overlay over the run HUD, deck_info the overlay over the in-game screen).
  Those two lists now include `src/ui/sidebar.c`, so the next change to the panel is scoped onto them
  instead of being discovered by the full sweep.

The frames were inspected before being accepted, not just re-recorded: the first capture showed the score
caption as `RCHTC` and five empty counter tiles, which is how the two defects above were found. After the
fix the panel reads: blind name strip / badge + "Score at least 300" + reward / Round-score pill / hand name
/ chips × mult / Run Info + Options beside 4 · 3, $0, 1/8 · 1.

### Verification

`make clean && make` — 0 · `make test` — 0 · `make pre-merge-check` — **0**, with the golden gate comparing
**25 of 25** screens, none failing (the 8 anchors it reports stale are older than this branch — collections,
run_setup, settings, title, lost_end and neighbours that this change cannot move).

### Deliberately not done

- **The element art is stretched, not re-baked.** The tiles (42×28 → 26×28), the pills (52×31 → 37×24) and
  the buttons (36×43 → 32×43) are drawn into their new rects from the old textures. The rounded corners
  survive; a re-bake at the new sizes, with the value field inside the tile, is a follow-up.
- **The band edge tints (§6.3, "edges") are not drawn.** There is a palette row for them and no numbered
  element; element 2 and 23 carry the tint instead.
- **The badge is 24×24.** That is the drawing's sprite slot; the atlas cell is authored at 34, so it is
  downscaled. It fits the band and leaves the info box its 58 px; a larger badge would push "Score at least"
  out of the box.
- **Glyph extents are not what overflow measures.** The check judges element rects; `1/8` at LARGE 1.0 is
  ~2 px wider than its 22 px field and overhangs onto the tile border. Text fit has its own audit
  (`ui_text_fit_report`).

## Follow-on — the review of #2557, and what a green gate did not catch

The gate above was green on a tree where the change did not reach the player. Four findings, in the order
they matter:

| finding | fix |
|---|---|
| **The 18 px never arrived.** `CANVAS_X` stayed 122, so 104–122 was empty felt and no card, joker or hand position moved — the headline promise of the ticket, unmet while every check passed | `CANVAS_X` = `SIDEBAR_X + SIDEBAR_W` (104) and `CANVAS_W` = `SCREEN_WIDTH −` that (376), both derived. `DECK_PILE_X` derived from `CANVAS_W` against the deck's 39 px right margin, so the pile stays at screen x=407 and the hand spline grows 246 → 264 — the gain reaches the cards instead of becoming a gutter. §7 gains a play-area row; the change record's "keeps its 358 px" row (the sentence that produced the do-nothing build) is corrected |
| **§6.3's accents were never applied.** Chips/mult/money still used §4's `#8BE9FD` / `#FF79C6` / `#F3C828` | `(0,153,255)`, `(255,85,85)`, `(255,187,85)`; the ante numerator shares the money accent; the shop subtitle keeps §3's gold through its own constant. The test reads the accents off the **built nodes**, so "the palette was applied" is a property of the element drawn |
| **`colors.h` gave the right conclusion for the wrong reason** ("8-bit vertex colours, so they show the sampled value") | `RGBA_TO_PSP` is byte packing (ABGR) and PSP vertex colour is 4444: the quantised value is what displays. The constants are the sampled source values; §6.3's "on PSP" column describes the pixels they produce |
| **Band 20 did not swap in the shop.** §6.2 gives it the next-blind preview; only band 3 swapped, so the shop still built a hand name and chips × mult for a hand that is not in play | band 20's occupant is the phase's: the shop builds the next blind's name and `<target> to beat` from two new element rows, and does not build the hand cluster (nor its pill overlays). The target is the **next** blind's, so the ante wrap after a boss reads the following ante's base — `game_get_ante_base_score()` only answers for `run.ante` |

Standards items from the same review:

- `SIDEBAR_BAND_BLIND_H` restated band 3's height beside the table that owns it → the slot entry reads
  `sidebar_band_height(SIDEBAR_BAND_BLIND)`.
- `SIDEBAR_OV_SHOP_INFO` was dead (no element row, no node, zero uses) → deleted.
- The overflow test's comment promised empty labels never overflow and then asserted the opposite for a
  label that had text → both halves are asserted now: text out of the panel is reported, the same rect
  emptied is not, and the walk restores the rect and the text.

Left open from that review, and why: the blind-select prompt's two rows (ud 3/4) are still re-derived in
the update walk instead of having table rows — giving them rows means two rows for one key, one per
occupant, which is the phase-dependent geometry the single-table rule exists to prevent and is its own
change; `generate_ui_assets.py`'s `SIDEBAR_BANDS` and the C table remain two frames converted by hand
(`test_sidebar_bake.c` still checks extent only); the `92` is still typed in both files; and
`ui_update_sidebar_data()` still re-stamps all rows every frame.

### Goldens (this pass)

A full sweep first, so the list is measured rather than predicted: **7 screens failed** the gate
(`ingame`, `shop`, `cashout`, `runinfo`, `booster`, `pause`, `booster_hand`) and three more moved under the
tolerance — `blinds` (592 px, the accents) and `won_end` / `lost_end` (144 px each, the playfield behind
their dim). All ten were re-recorded **one screen per `golden-update` invocation** — repeated `--screens`
flags override each other and the run still exits 0 — and each was verified by the second capture before
its anchor was kept (`1 recorded of 1 · 0 rejected`, ten times):

| screens | anchor |
|---|---|
| blinds, ingame, cashout, pause, won_end, lost_end | `55fbfc52` — build `v0.14.2-2058-g55fbfc52` |
| shop, booster, runinfo, booster_hand | `d55cc4e6` — the frames came out byte-identical to the previous recording (the only source change since was a comment in `shop.c`), so the label names the tree whose code produced them |

The second row is a label fix, not a second recording: `golden-record` deliberately keeps the previous
`game_build` when a frame is byte-identical, and check 8 of `check_golden_fixtures.py` (#1997) then asks
whether the named build's tree could have produced the bytes — with `src/screen/shop.c` in those four
screens' `sources`, it could not. Re-recording would have overwritten a correct baseline; the label moved
instead.

Not re-recorded, deliberately: `menu` (its 28 px is the compile-time `__DATE__ __TIME__` stamp, which no
re-record can settle), and the 6–14 px of capture noise on `title`, `settings`, `credits`, `stats`,
`collection*`, `profile`, `options`, `language`, `high_scores`. `deck_info` is byte-identical (0 px): its
overlay covers the panel and the playfield.

