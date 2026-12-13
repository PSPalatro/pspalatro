---
type: change
status: active
area: project
tags: [chg, src, ui, overlay, dead-code]
created: 2026-09-21
---
> **Citations are as-of this record's date.** Several `file:line` references below name code
> that has since moved or been removed — that is what the record is about. They are not stale
> references and `tools/audit_citations.py` reports them as `as-of`, not as drift.


# CHG-1736-overlay-container-dead-code

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

`docs/design/animation-timing.md` §2 named the shared overlay container's spring-driven alpha fade as
**unrealised** rather than describing it as a mechanism (CHG-1734), and filed the `src/` decision as
issue **#1736**. This branch makes that decision: the machinery is deleted, not wired up.

Read at the call sites, before this change:

- `g_overlay_fading` (`src/ui/ui.c:1274`) was written only as `0` — `src/ui/ui_builders.c:194` (show),
  `:230` (hide) and `src/ui/ui.c:1367` inside the fade block itself — so the block that read it in
  `ui_anim_update()` (`src/ui/ui.c:1344-1367`) was unreachable, and the `fade_alpha` it fed
  (`src/ui/ui_common.c:232`) was always 1.0.
- The overlay-stack comment above `ui_draw()` (`src/ui/ui.c:1612-1623`) documented a
  `ui_push_overlay()` / `ui_pop_overlay()` pair with spring-driven push/pop fades. Neither function
  existed anywhere in `src/`; the comment was the only occurrence.
- The node-spring branch of `ui_anim_update()` (`src/ui/ui.c:1324-1334`) was unexercised: nothing in
  `src/` assigned `UINode.spring.tension` (`src/ui.h:143`). Those two branches were the *whole* body
  of `ui_anim_update()`, so 16 call sites across the draw paths ticked a function that could not
  change anything.
- `g_overlay_stack` / `g_overlay_stack_sp` (`src/ui/ui.c:1279-1280`) were the rest of that push/pop
  story: the array was write-only, and the depth counter only ever answered "is an overlay active",
  which `g_active_overlay` already says.
- `ui_overlay_build_content()` has content cases for Collection, Profile and Language only
  (`src/ui/ui_builders.c:175-190`), while `ui_show_overlay(OVERLAY_OPTIONS)` was still called from
  `src/ui/ui_menu.c:38` and `src/input/input_menu.c:280`, `:556`, `:609`.
- `ui_build_settings()` (`src/ui/ui_settings.c:727`) had no `src/` caller — the live builder is
  `ui_build_settings_screen()` (`:743`) — and its only caller left in the tree was one unit test.

## Approach

**Decision: delete.** Wiring the fade up would re-introduce exactly what the port removed in
`6def387`: a spring at ζ≈0.17 that takes ~5s to settle, leaving a blank panel on screen. The
rationale for instant show/hide is already recorded with the code (`src/ui/ui_builders.c:210-211`
show side, `:221-223` hide side), so deleting the mechanism loses no information.

What the branch does, one piece of the container at a time:

- **The fade is gone.** `g_overlay_fading` (definition, `ui.h` extern, `externs.h` extern, the
  `HOST_TEST` extern in `ui_common.c`, both writes in `ui_builders.c`, the seven weak test
  definitions), the fade block in `ui_anim_update()`, and the `fade_alpha` plumbing in
  `ui_create_subpage_draw()` — which now paints the dim (`OVERLAY_BACKDROP_COLOR`) and the procedural
  panel (`COLOR_WHITE` border, `0xFF413B2B` fill) at one alpha.
- **The push/pop comment is gone**, with the state it described: `g_overlay_stack` and
  `g_overlay_stack_sp` are deleted, and `ui_is_overlay_active()` (`src/ui/ui_builders.c:161`) answers
  from `g_active_overlay != 0` — the same answer, from the state that already carried it.
- **The per-node spring is gone.** `UINode.spring` had no writer, so the field, the branch that read
  it and the function that contained the branch are all deleted — `ui_anim_update()` and its 16 call
  sites (`src/draw_ui.c`, `src/screen/{menu,blinds,ingame,shop,pause,runinfo,stats,endgame,credits}.c`,
  `src/ui/ui_high_scores.c`, `src/ui/ui_settings.c`). `ui_spring_update()` stays: it is what the card
  and booster `draw_spring` fields actually use.
- **The empty `OVERLAY_OPTIONS` push is gone.** This was the card's "intended dim layer or stray
  panel?" question, and it is answered below with a capture pair rather than by reading: the empty
  container painted a stray 440×250 panel behind the modal *and* a second full-screen dim. The four
  call sites drop the push, `panel_for_overlay()` loses its now-unreachable `OVERLAY_OPTIONS` case,
  and `OVERLAY_OPTIONS` itself is kept as an id-space entry with a note that nothing pushes it.
- **`ui_build_settings()` is deleted** and `test_settings_components.c`'s #1490 regression
  (`test_backdrop_is_painted`) is retargeted at `ui_build_settings_screen()` — the tree the router
  actually builds — so the trap it guards stays guarded with one builder instead of two. The
  `tests/unit/Makefile` comment above that suite's prerequisite list names the live builder too, since
  it was the only other place left saying "the tree `ui_build_settings()` builds".
- **The contract tests moved with the behaviour.** `test_input_menu.c`'s two "START opens Options"
  cases asserted `g_overlay_seen == OVERLAY_OPTIONS`; they now assert no push happened, with the
  reason beside them.

`docs/design/animation-timing.md` §2 is updated in the same branch: the "Unrealised" paragraph is
replaced by what the container is now, the Options paragraph states the modal is its own root and
that the container is not pushed for it, and the file:line cites that moved are re-pointed
(`ui_common.c:226`→`:225`, `:249`→`:237`; `ui_settings.c:814`/`:829-836`→`:756`/`:777-783`;
`ui_builders.c:224`→`:219`; `ui_settings.c:872`→`:813`; and, after the `github/main` merge,
`ui.c:1286`→`:1303`, `ingame.c:475-476`→`:477-478`).

## The `OVERLAY_OPTIONS` question, answered with a capture pair

Not a code-reading verdict: two emulator captures of the same frame, differing only in whether the
container push is present. The warp is a throwaway `RENDER_TEST_SCREEN == 11` branch in `src/main.c`
that enters `GAME_SUBSTAGE_MENU_OPTIONS` the way `menu_on_options()` does — **not committed**; the
control capture was taken before the change and the fixed capture after, both on
`--graphics=software` with the fixed 200-frame loop and the frame-120 dump
(`tests/integration/ppsspp_headless_smoke.sh`, `PSPalatro-verify-main` runtime).

- **The empty container did paint the 440×250 fallback panel.** In the control frame the panel's
  border is at `x=20` / `y=260` and its charcoal fill spans `x=22..458`, `y=12..258` — a grey rounded
  rectangle around the 280×220 options modal. In the fixed frame those same rows carry the dimmed
  menu. The two bands above and below the modal differ by 4200 and 3701 pixels (worst channel delta
  66 and 70); the modal's own interior (`110..370, 36..240`) differs by **0 pixels, worst delta 0**.
- **It dimmed the frame twice.** Mean luminance of the menu background outside every panel
  (`0..18, 100..180`): undimmed menu golden 106.8, control 29.3, fixed 53.9 — i.e. ~0.27× (two
  `0x88` layers) vs ~0.50× (one). The options modal's own backdrop already supplies the dim, so the
  container's was a second one on top of it.

So the container's role for Options was **not** an intended dim layer: it was a stray panel under a
duplicate dim, both removed by dropping the push. The modal's pixels are byte-identical either way,
which is the control that says the fix changed nothing else.

## Tasks

- [x] Read every dead call site named by the card (fade, push/pop comment, node-spring branch,
      `OVERLAY_OPTIONS` push, `ui_build_settings()`)
- [x] Decide: delete the machinery, not wire it up (rationale at `ui_builders.c:210-211` / `:221-223`)
- [x] Delete the fade, its globals, its `fade_alpha` reads and the push/pop comment + stack state
- [x] Delete `UINode.spring`, the unexercised branch, `ui_anim_update()` and its 16 call sites
- [x] Settle the empty `OVERLAY_OPTIONS` push with a two-capture emulator witness; drop the push
- [x] Delete the dead `ui_build_settings()`; retarget its #1490 regression test at the live builder
- [x] Update `docs/design/animation-timing.md` §2 (and the cites this change moved) in the same branch
- [x] Change record + `INDEX.md` row

## Verification

- **`make test`**: green on the branch tree (all suites passed). This is a real verdict here: the
  branch changes `src/`.
- **Gates**: `git clang-format --diff` clean on the changed lines; `python3 scripts/check-doc-index.py`;
  `bash scripts/check-chg-record.sh`; `make check-docs`; `bash scripts/check-context.sh`;
  `python3 scripts/check-test-reachability.py`.
- **Emulator witness**: two captures described above (`RENDER_TEST_SCREEN=11` warp, not committed).
  The control and fixed frames are kept with the card's evidence, not in the repo.
- **NOT verified**: the collection / profile / language container overlays were not re-captured. Their
  path is unchanged by this branch (`ui_show_overlay()` still builds content and flips `visible` in
  the same frame; only the dead writes around it were removed), but no capture pins that.
- **Reachability**: the branch commits are ancestors of `github/main` (`git merge-base --is-ancestor
  5821c16e github/main`, merge `7a1780c4` = PR #1745) and the merged tip carries the deletions —
  `g_overlay_fading` and `ui_anim_update` absent from `src/`, `ui_is_overlay_active()` reading
  `g_active_overlay != 0`, no "Unrealised" paragraph left in `docs/design/animation-timing.md`.
  `git diff --stat github/main HEAD` is *not* empty here: `github/main` advanced with a sibling commit
  (#1646 item 3, `773b4084`) while this PR was open, which the merge combined cleanly in a region this
  change does not touch.

## Context sync

- [x] Yes — `docs/design/animation-timing.md` §2 is the doc this change repairs (its "Unrealised"
  paragraph was written to be superseded by this branch). No other context file names the fade
  machinery; `docs/project/CONTEXT.md`, `REFERENCES.md`, `WORKFLOWS.md` and `ARCHITECTURE.md` are
  unaffected (no build/test/deploy command and no layer changed).

## Notes

- **`OVERLAY_OPTIONS` is kept, unused.** The id space next to `UI_SCREEN_OPTIONS` is the reason; the
  define carries a note that no screen pushes it, so the next reader does not have to re-derive why.
- **The `ui_anim_update()` deletion is the largest mechanical part** (16 call sites, 12 files). It is
  one line each; the risk is a merge conflict with a sibling lane editing the same draw functions,
  not a behaviour change. Nothing in the removed function could affect a frame — its two branches
  were the dead spring walk and the dead fade.
- **`src/ui/ui_builders.c:1530` still says "ui_build_settings / ui_update_settings moved to
  ui/ui_settings.c"**, which is a historical breadcrumb for readers arriving from an older cite. It is
  left alone on purpose; the deleted function is documented where the live one is.
- **The witness warp was reverted before the commit** (`src/main.c` is not in the branch diff), so no
  capture hook is added to the RENDER_TEST screen table by this change. A durable `runinfo`-style
  screen number for the options modal would be a separate card.
- **Hotspot**: this branch deletes one line each in `src/screen/{menu,blinds,ingame,shop,pause,runinfo,
  stats,endgame,credits}.c` and `src/draw_ui.c` — all inside the screens' draw functions, which is
  where sibling animation lanes also edit. A merge that conflicts there is a keep-both.

## See Also

- [[docs/design/animation-timing|Animation Timing Spec]]
- [[docs/changes/CHG-1734-animation-timing-overlay-mechanisms|CHG-1734 — the §2 rewrite that filed #1736]]
- [[docs/changes/CHG-1490-settings-backdrop|CHG-1490 — the settings backdrop trap]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
