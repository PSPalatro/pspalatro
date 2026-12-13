---
type: change
status: active
area: project
tags: [chg, docs, anim, timing]
created: 2026-09-21
---

# CHG-1740-animation-timing-unused-easings

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

`docs/design/animation-timing.md` §6 ("Easing reference") is the owner table a new animation picks
its curve from, and its "Use case" cell for each entry is a claim that some animation plays it. Two
of the six rows named an animation the port does not run:

| Function | Use case | Visual |
|----------|----------|--------|
| `ease_out_bounce` | Card dealing landing | Small bounce on final position |
| `ease_out_back` | Overshoot effects (shop fly-in end) | Slight overshoot past target |

- **The shop fly-in is `ease_out_cubic`, not `ease_out_back`.** The slide-up is
  `src/screen/shop.c:472-478` with the easing at `src/screen/shop.c:476` (`float _eased =
  ease_out_cubic(_progress);`, `_adj_y += 60.0f * (1.0f - _eased)`), and the shelf draw loop has no
  second/overshoot pass behind it.
- **The run-start card deal is the same curve.** The per-card loop at
  `src/screen/menu.c:279-292` drives the dealt card's position, its 360° angle and its scale from one
  `ease_out_cubic(card_t)` call (`src/screen/menu.c:287`). Nothing bounces on landing.
- **Neither enum member has a caller.** `EASE_OUT_BACK` and `EASE_OUT_BOUNCE` appear in `src/` only
  as enum members (`src/anim_track.h:12`) and as cases of the easing switch
  (`src/anim_track.c:91-92`); no `anim_to()` / `anim_create_track()` call site passes either, so
  both branches are unreachable, and `ease_out_back()` (`src/ease.h:39`) and `ease_out_bounce()`
  (`src/ease.h:47`) have no other reference in the tree.

The wider measurement: of the ten `AnimEaseType` members (`src/anim_track.h:9-12`), **three** are ever
passed — `EASE_LINEAR` (`src/game_state.c:902`), `EASE_IN_QUAD` (`src/game_state.c:836`, `:940`) and
`EASE_OUT_CUBIC` (`src/game_state.c:812`, `:826`, `src/ui/sidebar.c:394`). The other seven
(`EASE_OUT_QUAD`, `EASE_IN_OUT_QUAD`, `EASE_IN_CUBIC`, `EASE_IN_OUT_CUBIC`, `EASE_OUT_EXP`,
`EASE_OUT_BACK`, `EASE_OUT_BOUNCE`) are handled by the switch (`src/anim_track.c:83-92`) and never
reached.

This is the class #1730 and #1733 repaired — a mechanism claim with no call site — but on the owner
doc rather than a satellite, which is why it is its own record. Nothing goes red on the drift:
`scripts/check-doc-index.py` bounds the paths and lines §6 cites, and none of them is dead; what it
cannot see is that the *animation* named beside a live function does not exist.

## Approach

Rule, same as #1730/#1733: **reconcile the claim against the call site, cite `file:line`, leave alone
what already matches, and do not take the card's prose as given.** No `src/` change follows — the
port is the authority and the doc had drifted. Issue **#1740** carries the defect; **#1736** (the
unreachable overlay alpha fade) is a different, already-filed `src/` cleanup and is untouched here.

What §6 says now, row by row:

- **`ease_out_cubic`** — kept as "Primary", now naming the six direct call sites the draw code uses it
  at rather than asserting "most animations": the splash (`src/draw_ui.c:734`), the menu title/logo
  (`src/screen/menu.c:164`), the run-start deal (`:287`), the blind reveal (`src/screen/blinds.c:31`)
  and the shop fly-in (`src/screen/shop.c:476`).
- **`EASE_IN_QUAD`** — was "Fade-out transitions". Real call sites: the pane slide's **outgoing**
  kick (`src/game_state.c:940`, `transition_alpha → 1.0` over `TRANSITION_SLIDE_OUT_SEC`) and the
  #844 fade to black (`:836`, 0.15s). The cell now says "the outgoing half of a transition" and
  "not a fade-only curve", because the old wording read as if the #1676 pane slide were still the
  pre-#1676 fade that #1676/#1724 removed — §1's own transition table uses the same member for the
  slide, so §6 now agrees with it.
- **`EASE_OUT_CUBIC`** — was "Fade-in transitions, money tween". Now "the incoming half" (the pane
  slide-in `src/game_state.c:812`, the mask's reveal `:826`) plus the money count-up
  (`src/ui/sidebar.c:394`), so the pair with `EASE_IN_QUAD` reads as two halves of one mechanism.
- **Sine decay** — left as a live row (the claim is true), with the cite that makes it checkable: a
  raw `sinf()` over the decrementing `pulse_timer` (`src/draw_gameplay.c:97`), not a shared easing.
- **`ease_out_bounce`** — the "Card dealing landing" cell was changed to **Unused**, naming the deal
  that actually runs (`src/screen/menu.c:287`).
- **`ease_out_back`** — the "Overshoot effects (shop fly-in end)" cell was changed to **Unused**,
  naming the fly-in that actually runs (`src/screen/shop.c:476`).
- **One row added under the table — the unreachable vocabulary.** That seven of ten members have no
  caller is the sentence the two corrected rows are a symptom of; it is stated once, with the
  members, the switch, and the `src/ease.h` lines behind them, and closes with the three curves the
  port does play.
- **The two duplicate-cubic rows are explained, not merged.** `ease_out_cubic` is the inline function
  called directly and `EASE_OUT_CUBIC` the enum member passed to a track
  (`src/anim_track.c:88`); the rows stay because a caller picks by entry point, not by curve.

The rows were corrected rather than dropped: `src/ease.h` and the enum still carry the functions, and
the table documents the vocabulary. The defect was the invented use case, not the entry.

**§7 was checked and needed no change.** The card asked whether §7's "Use spring
(`ui_spring_update`) for UI overlay show/hide" contradicts §2's decision note. It already reads "Use
spring (`ui_spring_update`) for card and booster motion (§2), never for UI overlay alpha"
(`docs/design/animation-timing.md:216`) — corrected by #1734 in commit `3c41e4e6`, which is an
ancestor of this branch's base. Read against §2 (`:148-151`) it matches the code (`src/screen/shop.c:255`,
`src/game.c:820-825`), so it was left byte-identical. **The card's §7 premise was stale, not wrong.**

## Tasks

- [x] Read §6 and decide per row whether the "Use case" cell names a call site
- [x] Grep `anim_to()` / `anim_create_track()` call sites for `EASE_OUT_BACK` / `EASE_OUT_BOUNCE`
      before writing: none passes either
- [x] Correct the `ease_out_bounce` and `ease_out_back` cells to Unused, naming the deal and fly-in
      that really run
- [x] Reconcile the `EASE_IN_QUAD` / `EASE_OUT_CUBIC` cells with §1's transition table
- [x] State the unreachable vocabulary once under the table
- [x] Check §7's spring note against §2 (already correct since #1734) — no change
- [x] File issue #1740 (`documentation` + `tech-debt`)
- [x] Change record + `INDEX.md` row

## Verification

- **Documentation gates** on the branch tree, all green:
  `python3 scripts/check-doc-index.py` — "docs corpus ok: 118 document(s) reachable from
  docs/README.md, all marked, every link resolves, every backticked repo path resolves";
  `bash scripts/check-context.sh` — all references valid; `make check-docs` — green;
  `bash scripts/check-chg-record.sh` — "CHG-1740: filename, H1 and INDEX row agree; id unique on
  github/main"; `bash tests/unit/check_doc_index_selftest.sh` — 23 cases, each rule bites, the clean
  corpus passes (the checker is not touched by this branch).
- **Every `file:line` the new §6 text and this record cite was read back at that line** (a readback
  script printing each `sed -n <line>p`), and the two dead members were confirmed by
  `grep -rn "EASE_OUT_BACK\|EASE_OUT_BOUNCE" src/` returning only `src/anim_track.h:12` and
  `src/anim_track.c:91-92`.
- **`make test`** — green, "All suites passed" (the screen-router suite included). This branch
  changes no `src/` file, so for it `make test` is a **tree-soundness check**, not a verdict on the
  change: it asserts the tree this documentation describes still builds its suites and passes its
  fixture gates. Nothing is waived.
- **PSP build** — not run: no `src/` file is touched, so there is nothing for it to judge.
- **NOT verified here**: any runtime claim. No emulator witness was produced for the fly-in, the deal
  or any easing; every statement is read from the call site cited beside it.
- **Reachability**: `git diff --stat github/main HEAD` empty after the merge (fetched `github/main`
  first — it moves every few minutes).

## Context sync

- [x] Yes — `docs/design/animation-timing.md` §6 is the file this change repairs; the corrected
      sentences are inside it and no other context file owns the easing vocabulary
      (`docs/project/CONTEXT.md`, `REFERENCES.md`, `WORKFLOWS.md` and `docs/ARCHITECTURE.md` name no
      easing function). `bash scripts/check-context.sh` passes.

## Notes

- **Scope call beyond the card's two rows**: the `EASE_IN_QUAD` / `EASE_OUT_CUBIC` cells were
  corrected as well. Both had call sites, so neither is the card's defect, but "Fade-out/In
  transitions" repeated the pre-#1676 fade language §1 and #1676/#1724 spent three changes removing,
  and on the same §6 the card asked me to audit row by row. Revert path is those two table rows.
- **Scope call: a new paragraph was added**, not only the two cells. Seven of ten enum members having
  no caller is what makes the two dead use cases possible; naming it once is cheaper than one
  reviewer per row. It is prose plus cites, no new mechanism.
- **The card's `src/screen/shop.c:472-478` / `:476` cites were re-read and are exact** (60px slide-up,
  `_i * 6.0f` stagger, 24-frame duration, `ease_out_cubic`). The card's count of "no caller" for
  `EASE_OUT_BACK` was confirmed by grep across `src/`, not taken from the card.
- **`ease_out_exp` / `EASE_OUT_EXP` are in the same state** and are named in the new paragraph rather
  than given a row of their own — the table lists the curves a caller might reach for, and a seventh
  "Unused" row would obscure the two the card was filed about.
- **No `src/` change, so nothing is fixed by the port here.** If a future animation wants an
  overshoot or a bounce, the curve exists in `src/ease.h` and the enum; it just has never been
  played, and §6 now says so instead of implying a shop fly-in ends on it.
- **Hotspot**: `docs/design/animation-timing.md` is also card t_9616a8df's file (§2). That card
  landed first — PR #1738, merge `9f859e63` — and this branch is based on a tree that contains it, so
  there is no second writer in flight.

## See Also

- [[docs/design/animation-timing|Animation Timing Spec]]
- [[docs/changes/CHG-1734-animation-timing-overlay-mechanisms|CHG-1734 — §2's four overlay mechanisms]]
- [[docs/changes/CHG-1730-satellite-transition-tables|CHG-1730 — the satellite transition tables]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
