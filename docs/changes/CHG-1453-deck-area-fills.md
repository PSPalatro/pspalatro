---
type: change
status: archived
area: project
tags: [chg, deck,area,fills]
created: |
---

# CHG-1453-deck-area-fills

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-15 |
| Last updated | 2026-09-15 |
| Owner | build agent |

## Context

`rs_deck_area` (`src/ui/ui_run_setup.c`) is the deck carousel's container: a 280×72 rect declaring
`.no_fill = false, .color = COLOR_PANEL_BG, .corner_r = 4.0f` — i.e. a visible background with rounded
corners. It was declared `.type = UI_LABEL`, so it has never drawn a pixel: `ui_draw_leaf()`
(`src/ui/ui.c`) handles `UI_LABEL` in the label branch, which renders text and nothing else. Only the
container types reach the fill branch of `ui_draw()`. #1453 was filed from the "deliberately not touched"
list in CHG-1434, which found this while fixing the same mistake on `rs_backdrop`.

The mistake is a class, not a node. Declaring a fill on a type that cannot paint one is silent in both
directions: nothing warns, and — when the node is a backdrop — the node still satisfies
`ui_tree_has_backdrop()`, so its presence *suppresses* the shared dim while painting nothing of its own.
That is exactly how #1434's run-setup backdrop left the menu undimmed behind the panel.

A sweep of every `ScreenDef` literal in `src/` for `.color` set with `no_fill` absent or false found four
hits in three files:

| Def | Type | Verdict |
|-----|------|---------|
| `rs_deck_area` (`src/ui/ui_run_setup.c`) | `UI_LABEL` | dead fill — this issue |
| `rs_stake_area` (`src/ui/ui_run_setup.c`) | `UI_LABEL` | dead fill, same declaration, same screen |
| `backdrop` (`src/ui/ui_cashout.c`) | `UI_LABEL` | dead fill *and* a suppressed dim — the #1434 shape |
| `rs_start_btn` (`src/ui/ui_run_setup.c`) | `UI_BUTTON` | false positive — buttons fill in `ui_draw_leaf()` |

`rs_seed_area` (also `src/ui/ui_run_setup.c`) declares `no_fill = true` and no colour, so it declares
nothing and is untouched.

Both fixed wells are on the `run_setup` golden screen, so the change is pinnable; the cashout backdrop is
not (see Approach).

## Approach

- `src/ui/ui_run_setup.c` — the deck and stake carousel containers are declared `UI_HBOX`, the container
  type `ui_overlay_builder()` already uses for the same job (CHG-1434). Their declared colour, corner
  radius and focus order are unchanged; only the type moves the node onto a path that can fill.
- `src/ui/ui_cashout.c` — the full-screen backdrop is declared `UI_HBOX` for the same reason. It is the
  #1434 shape: `OVERLAY_BACKDROP_COLOR` + `OVERLAY_LAYER_BACKDROP`, unpainted, with the shared dim
  suppressed by its own presence.
- `tests/unit/test_run_setup_components.c` — the class gets an invariant instead of another node-by-node
  assertion: `type_can_paint_fill()` names every type with a fill site in `ui.c` (container branch, plus
  `UI_BUTTON`'s body, `UI_IMAGE`'s texless placeholder and the `UI_SLIDER` track), and a loop over the
  whole `run_setup_def` table asserts that no def declares a fill its type cannot paint. It reports every
  offender in one run rather than aborting on the first. The existing #1434 assertion uses the same
  predicate, so the two defects now share one definition of "can paint".
- Why the table and not the node: this is a *declaration* mistake, so the invariant belongs where
  declarations live. The predicate's one false positive (`rs_start_btn`) was surfaced by the loop on its
  first run — which is the argument for the loop: `UI_BUTTON` fills, but in a different function.

Deliberately **not** done:

- **The wells' geometry is not adjusted.** Painting the deck well is what #1453 asks for, and it makes the
  declared plate visible for the first time: `COLOR_PANEL_BG` (0xFF333333, measured #333333 in the
  re-captured frame) on a panel whose plate reads #2B3B41. Two consequences are visible in the new golden
  and are flagged for the owner rather than "fixed" silently inside a type fix: the pagination dot row
  (y 132–140) straddles the deck well's bottom edge (y 134), and the stake well (h 48, ending y 188) does
  not contain the "No stake modifiers" badge that hangs below it, while the deck well does contain its own
  badge. Resizing either plate, or dropping the declaration with `no_fill = true` (the one-word
  alternative that restores the previous look exactly), is a design call.
- **Item 2 of #1453** (the other substages drawing over the menu chrome; settings leaves ~2 px slivers of
  the button row) is untouched: each of those screens needs its own golden before the result is
  verifiable, and none has one.

## Tasks

- [x] Sweep every ScreenDef literal for a declared fill on a type that cannot paint one
- [x] `rs_deck_area` + `rs_stake_area` declared `UI_HBOX`
- [x] `backdrop` in `src/ui/ui_cashout.c` declared `UI_HBOX`
- [x] Class invariant `test_declared_fills_are_paintable` over the whole run-setup def table
- [x] Teeth: the invariant fails on the pre-fix source, naming the offending def
- [x] Re-capture the `run_setup` golden and re-run the whole set
- [x] Prove the change is confined to the two wells (old vs new frame)

## Verification

- [x] Build passes (`make clean && make`) — clean PSP build, 0 error lines, fresh `EBOOT.PBP`
      (10,910,943 bytes, 00:17), deploy guard satisfied
- [x] Tests pass (`make test`) — `HOST_TEST_RC=0`, all suites passed, including the new invariant:
      6 declared fills in `run_setup_def`, 0 unpaintable
- [x] Teeth (`make test` on the pre-fix source) — the invariant aborts rc 134 with
      `DEAD FILL: rs_deck_area (type 4) declares color 0xFF333333`
- [x] Golden re-captured (`make golden-update GOLDEN_SCREENS=run_setup:5`) —
      sha256 `9cbae28accfde268…` → `47b7ee40044035d0…`
- [x] Whole set (`make golden-test`) — the other five frames byte-identical
- [x] Confinement (old vs new `.raw`, 480×272×4) — 26,146 px changed (20.03%), bounding box
      x 90..389 / y 62..187, **0 changed pixels outside the two declared rects**
      (deck 90,62,370,134 ∪ stake 90,140,390,188). Measured well interior: `#333333`
      (`COLOR_PANEL_BG`) against the panel's `#2B3B41`
- [x] Visual verification — frame reviewed after re-capture; the wells read as lighter inset bands, no
      artefact beyond the two geometry notes below

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- The golden capture rewrites `tests/integration/golden/golden.json` in its own serialisation; one
  `clang-format -i` afterwards is what keeps the diff to the changed provenance values (CHG-1430, #1440).
- The capture needs `Balatro.exe` in the runtime dir it is pointed at: `make deploy-ppsspp` lays out the
  flat assets but does not copy the archive, and the smoke script's preflight reports it as
  "archive not found in --runtime dir" (not as a missing asset).
- The cashout fix is **not** pinned by a golden: the gate's set is menu/title/blinds/ingame/shop/run_setup,
  and the cashout substage has no warp (`DEBUG_WARP_STAGE` selects stages; cashout is entered by winning a
  blind), so reaching it in the harness would mean a new `RENDER_TEST_SCREEN` branch in the protected
  `src/main.c`. It is fixed here because it is the same defect class and the same mechanism as the
  #1434-verified `rs_backdrop`; its pixels are unverified and that is recorded rather than implied.
- Rebase onto a moved `main` conflicts on `docs/changes/INDEX.md` (append-only, two branches appending
  rows). Resolving it by `git add` alone commits the conflict markers: both rows are present, so the file
  looks correct in a diff, and the fast lane runs at commit time — not at rebase time — so nothing
  objects. Check `git show HEAD:docs/changes/INDEX.md | grep -c '<<<<<<<'` after any such rebase. There is
  no gate in this repo that greps tracked files for conflict markers; that is a cheap one to add.
- Follow-ups worth filing if this lands: item 2 of #1453 (substages over the chrome), and a visual gate for
  the cashout screen.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
