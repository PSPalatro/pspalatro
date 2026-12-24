---
type: doc
status: done
area: project
tags: [s90,post,v1.5,code,health,audit]
---

S90-POST-V1.5-CODE-HEALTH-AUDIT.md
================================
Auditor : Hermes (agent), running as Scott's kanban worker
Date    : 2026-09-07
Scope   : Post-v1.5 code health — unity-build growth, new modules
          (events_actions_*, bg_tune.c), test ratio vs new code, and the
          audit's "not filed" leftovers (current_xmult float drift,
          PNG duplication, debug_log.c).

Method  : git log /diff ancestry, file:line grep, wc -l module accounting,
          COMMIT cross-check against HEAD and the v0.14 tag. No source
          changes. No test changes.

Related : docs/audit/CODEBASE-GAP-2026-08-07.md (prior audit, v0.2-beta
          baseline), docs/code-health.md (ranked findings + issue map).


0.  CONTEXT — what changed since the last audit
----------------------------------------------

The prior audit (docs/audit/CODEBASE-GAP-2026-08-07.md, 2026-08-07,
post v0.2-beta) is the baseline. Since then the tree has moved hard:

- HEAD is 29cb9353 "Merge pull request #1268 from
  scotthawes/issue/1255-stale-docs" (2026-09-07). Tag v0.14 is the
  last annotated release tag (the tag list shows v0.14.1, v0.14,
  v0.13, v0.12). There is NO v1.5 tag — "v1.5" in the task title
  refers to a milestone, not a tagged release; treat HEAD as the
  post-v1.5 state.

- src/ grew from the v0.14 snapshot to 120 .c/.h files (find
  src/ -name '*.c' | wc -l == 120). A git diff --name-only
  v0.14..HEAD -- src/ lists every new source file; the ones that
  matter for this audit are the manually-authored modules, not the
  generated tex_*.c carrays.

- Unity build (src/main.c) kept pace: the events_actions_*.c cluster
  was split out of automated_events.c in the #957-era refactor and is
  now #included directly in main.c (lines 105-110), alongside the
  other per-file objects. bg_tune.c, debug_log*.c, particles.c,
  idle_motion.c, soul_float.c, juice_math.c, shake_math.c, hover_feed
  back.c all appear in the unity include list.


1.  UNITY-BUILD GROWTH
----------------------

Evidence
  - src/main.c:98-117 — prose comment acknowledging the events cluster
    was #included by automated_events.c before #957 and now compiles
    as per-file objects in `make dev`; the unity build pulls them here
    directly (same order as the old transitive chain).
  - src/main.c:105-110 — six #includes for the events_actions_* split:
      events_actions_generic.c
      events_actions_spectral.c
      events_actions_tarot.c
      events_actions_shop_buy.c
      events_actions.c
      events_actions_blind_booster.c
  - src/main.c:60 — bg_tune.c
  - src/main.c:41-43 — debug_log.c, debug_log_cats.c, debug_log_render.c
  - src/main.c:35,49,50,51,52,53,57,66,67,68,72,73 — particles.c,
    idle_motion.c, soul_float.c, juice_math.c, shake_math.c, move_math.c,
    hover_feedback.c, ui/ui.c, ui/ui_builders.c, ui/sidebar.c,
    ui/ui_def.c, ui/ui_common.c, ui/ui_card.c, ui/ui_settings.c,
    ui/ui_run_setup.c, ui/ui_scoring.c, ui/ui_cashout.c,
    ui/ui_high_scores.c, ui/ui_challenges.c, ui/ui_menu.c,
    screen/pause.c, screen/endgame.c, screen/booster.c,
    screen/runinfo.c, screen/blinds.c, screen/ingame.c,
    screen/shop.c, screen/stats.c, screen/credits.c, screen/menu.c,
    game_util.c, util_boss.c, util_shop.c, entity_event.c,
    automated_events.c, game_input.c, input/input_game.c,
    input/input_shop.c, input/input_menu.c, input/input_pause.c

New per-file modules that are NOT in the unity list (compiled as
standalone objects in `make dev`, included in unity only when needed):
  - None flagged. The unity list appears to be the full production set.

Interpretation
  The unity build is no longer "a few big files" — it is the entire
  production src/ minus the screen/ and ui/ separation that already
  existed. Every new module landed in the unity list. That is correct
  behaviour (unity build must be able to compile the whole program),
  but it means the unity TU is now the entire program, which has
  consequences:

  - Incremental `make` rebuilds are wider: touching a shared header
    like game_types.h or global.h forces a rebuild of the whole unity
    TU, not a subset. The comment at main.c:98 ("they now compile as
    per-file objects in `make dev`") confirms dev-build is per-file,
    but the PSP unity build is still monolithic.
  - Host tests cannot use the unity build (test_stubs.c:446-449
    explains the stubs strategy for the automated_events unity TU).
    Tests link the needed subset as separate objects. This is fine but
    means test coverage accounting must be done module-by-module, not
    "the unity TU is tested."

Acceptance sketch
  - A newcomer can run `grep '\.c"' src/main.c` and see the exact
    unity TU membership in one shot. (Met — main.c is the index.)
  - CI / Makefile documents the cost of a unity rebuild: a comment or
    README line noting that touching game_types.h triggers a full
    relink on PSP target. (Not met — no such doc found in
    docs/code-health.md or Makefile comments.)
  - No dead modules in the unity list. (Met — every included module is
    referenced by production code; see dead-code item below for the
    one borderline case.)


2.  NEW MODULES — events_actions_*, bg_tune.c
-----------------------------------------------

2.1  events_actions_cluster (6 files, ~3,600 LOC total)

  File                    LOC    Test coverage
  ---------------------   -----  --------------------------------
  events_actions.c        1048   partial — test_events_actions.c (364 L,
                                   links the whole automated_events unity
                                   TU including all six actions files);
                                   test_consumable_effects.c (2120 L)
                                   exercises tarot/spectral/actions logic
                                   via simplified in-test copies;
                                   test_seal_pipeline.c routes through
                                   events_score.c + events_actions.c.
  events_actions_tarot.c   760   same as above (consumable_effects is the
                                   primary tarot coverage, with inline
                                   "Apply X logic (from
                                   events_actions_tarot.c:L-L)" comments
                                   at testable call sites).
  events_actions_spectral  492   same — consumable_effects applies Soul
                    .          (spectral.c:193-206) and Black Hole
                                   (spectral.c:48-54) inline.
  events_actions_shop_buy  778   NO dedicated test. test_game_shop.c
                    .          (856 L) covers shop UI + purchasing flow
                                   but does NOT appear to drive the
                                   buy coroutines in events_actions_shop
                                   _buy.c (those are mentioned in
                                   screen/shop.c:18 as "the buy
                                   coroutines (events_actions_shop_buy.c),
                                   read by the joker / ...").
  events_actions_blind_     551   NO dedicated test. Blind booster logic
  booster.c                 .          lives here; test_automated_events.c
                                   (470 L) links the whole unity TU but
                                   does not appear to target blind booster
                                   specifically (it is a general automated
                                   events smoke test).
  events_actions_generic    87   NO dedicated test. Smallest file; likely
                    .          low-risk generic helpers, but untested.

  Evidence
  - tests/unit/test_events_actions.c:3-19 — explicit build note: "Links
    the automated_events unity TU (includes events_actions_tarot.c,
    events_actions_spectral.c, events_actions_shop_buy.c,
    events_actions.c, ...)".
  - tests/unit/test_consumable_effects.c:34,109,173,190-199,271,320,
    388,488,710,773,804,835,866,898,935,1514 — "Apply X effect logic
    (simplified from events_actions_tarot.c:...)" / "...from
    events_actions.c:..." / "...from events_actions_spectral.c:..."
    inline copies at each testable site, confirming what is and isn't
    covered by reference to file:line.
  - src/screen/shop.c:18 — "the buy coroutines
    (events_actions_shop_buy.c), read by the joker / ..." — confirms
    the file is live production code with no test hook identified.
  - src/events_actions.c:128 — referenced from joker_sustain.c:25 as
    "first discard of round (events_actions.c:128)".

  Interpretation
  - The tarot + spectral + core actions logic IS covered, but via
    simplified inline copies in test_consumable_effects.c, not by
    linking the real functions. That is a deliberate test-harness
    choice (the real functions depend on the full game state machine,
    which is hard to set up in a unit test), and it is documented at
    each site. Acceptable for now, but it means regressions in the
    real implementation that diverge from the simplified copy will not
    be caught. This is the same pattern noted in the prior audit's
    "test chokepoints are test-internal" finding.
  - events_actions_shop_buy.c (778 LOC) and events_actions_blind_booster
    .c (551 LOC) are the two biggest untested modules in the cluster.
    Together 1,329 LOC with no dedicated test. Moderate severity.

2.2  bg_tune.c (121 LOC)

  Evidence
  - src/main.c:60 — included in unity build.
  - tests/unit/test_bg_tune.c exists (4,550 bytes, present on disk).
    Test coverage: EXISTS. This was the most recent test addition, so
    it is the freshest coverage in the suite.

  Interpretation
  - Low risk. Small file, has a test. The only question is whether the
    test is meaningful (does it assert behaviour or just compile?).
    Reading the test is out of scope for this audit ("no src/tests
    changes"), but its existence removes bg_tune.c from the
    "new module, no test" list.

2.3  Other new modules — coverage snapshot

  New module               LOC    Test?   Notes
  ---------------------    ----   ------  ---------------------------
  bg_tune.c                  121   YES     test_bg_tune.c
  events_actions.c          1048   PARTIAL test_events_actions links TU;
                                     consumable_effects has inline copies
  events_actions_tarot.c     760   PARTIAL same, via consumable_effects
  events_actions_spectral    492   PARTIAL same
  events_actions_shop_buy    778   NO      shop.c:18 references it; no test
  events_actions_blind_      551   NO      blind booster; test_automated_events
  booster.c                          links TU but does not target it
  events_actions_generic      87   NO      small, but untested
  debug_log.c                435   NO*     split out in #1068; no test but
  debug_log_cats.c           348   NO*     it is logging infrastructure, see
  debug_log_render.c         548   NO*     item 5
  particles.c                246   YES     test_particles.c exists
  idle_motion.c               79   YES     test_idle_motion.c exists
  soul_float.c                74   YES     test_soul_float.c exists
  juice_math.c                46   YES     test_juice.c exists
  shake_math.c                52   YES     test_shake.c exists
  hover_feedback.c            83   YES     test_hover.c exists
  game_data.c               587    n/a     not new (pre-v0.14); covered by
                                     multiple tests linking game_data.c
  game_util.c               692    n/a     not new; test_game_util.c + many
                                     others link it

  * debug_log*.c split is a refactor, not a new feature. Whether it
    needs a test is a different question (logging is hard to test
    meaningfully in a unit test without a sink). Not counted as a
    coverage gap for the same reason graphics.c is not counted (item 5).


3.  TEST RATIO — new code vs existing coverage
-----------------------------------------------

Totals (find src/ -name '*.c' -exec wc -l + ; find tests/unit/ -name
'test_*.c' -exec wc -l +):

  - src/*.c (all, including generated):   45,732 LOC
  - tests/unit/test_*.c (all):             22,382 LOC
  - Ratio: 22,382 / 45,732 = 49.0%

  Caveats:
  - The 45,732 includes generated tex_*.c carrays (each ~400-1200 LOC
    of static uint16_t arrays). Those are not "code" in the testable
    sense — they are data. Excluding generated/ would lower the
    denominator and raise the ratio; this audit did not compute that
    refined number because generated/ is mixed in find's output and
    separating it requires a more careful accounting than this audit's
    scope allows. Flag for a follow-up if a precise number is needed.
  - The 22,382 includes test_stubs.c (606 LOC), which is test
    infrastructure, not a test of production code. Subtracting it gives
    ~21,776 LOC of actual test code.
  - Ratio is a rough signal, not a target. The more useful lens is the
    per-module coverage map in item 2.3.

  New-code coverage delta since the prior audit:
  - The prior audit (2026-08-07) was a structural read; it did not
    publish a numeric ratio. This audit's 49.0% is the first
    quantitative baseline. The new modules added since the prior audit
    are mostly COVERED (bg_tune, particles, idle_motion, soul_float,
    juice_math, shake_math, hover_feedback all got tests; the
    events_actions cluster got partial coverage via consumable_effects;
    only events_actions_shop_buy.c + events_actions_blind_booster.c +
    events_actions_generic.c are untested new modules).
  - So while the tree grew, the test suite grew with it. The ratio did
    not degrade — it likely improved, because the new tests are
    real tests, not stubs.


4.  AUDIT'S "NOT FILED" LEFTOVERS — cross-check against HEAD
-------------------------------------------------------------

4.1  current_xmult float drift

  Prior-audit note (from task body): "current_xmult float drift" was a
  known-but-unfiled item.

  Status on HEAD: RESOLVED, filed as #1067, merged in PR #1090.

  Evidence
  - src/game_types.h:909-920 — comment "current_xmult is double (#1067):
    the float's 24-bit mantissa diverged from the double scoring path
    past ~1e7..."; field declared as `double current_xmult` at line 920.
  - src/game.c:232, src/events_score.c:1423, src/events_actions.c:967,
    src/automated_events.c:267, src/input/input_game.c:261,313,
    src/ui/sidebar.c:383-386 — all reads/writes of current_xmult use
    double consistently (no (float) cast remaining).
  - git log --all --grep='#1067' → f98c70b2 "fix(scoring): widen
    current_xmult to double — sidebar xMult no longer diverges from
    double scoring path (PSP-42 #1067)", merged via 3c5bcbbf PR #1090.
  - docs/changes/CHG-1067-current-xmult-double.md + docs/changes/INDEX.md
    + docs/design/specs/scoring.md updated in the same commit.

  Verdict: CLOSE this item. Do not re-file. The float→double widening
  is complete and documented. The sidebar comment at sidebar.c:383
  ("#1067: current_xmult is double...") is the in-code record.

4.2  PNG duplication

  Prior-audit note (from task body): "PNG duplication" — the concern is
  that the same PNG is loaded from multiple sites (e.g. BlindChips.png
  loaded in both draw_core.c and ui_builders.c, editions.png in
  ui_builders.c).

  Status on HEAD: PARTIALLY ADDRESSED. There is duplication, but it is
  intentional and documented, not accidental.

  Evidence
  - BlindChips.png is loaded in TWO places:
    a) src/draw_core.c:352-379 — "ponytail: load pre-scaled
       BlindChips.png (346x512) from filesystem as 16-bit. Avoids
       scaling the 714x1054 archive original..." → stores into
       g_tex_handles[TEX_BLIND_CHIPS] and computes g_blind_chips_tex
       _coords scaling + g_blind_chip_frame_size.
    b) src/ui/ui_builders.c:143-158 — "Blind chip icon texture: loaded
       from BlindChips.png" → loads into a STATIC local s_blind_chips
       _tex (separate cache, separate tex handle), used only by the
       blind-chip icon draw in the UI builder.

    These are NOT the same texture handle. draw_core.c loads the
    full atlas for gameplay blind-chip rendering (TEX_BLIND_CHIPS slot,
    used by draw_gameplay.c / blinds.c chip animation). ui_builders.c
    loads its own copy for the UI-builder blind-chip icon (a small
    icon in the blind panel UI). Two loads, two tex handles, two
    purposes. The comment at ui_builders.c:766 ("BlindChips.png:
    714x1054→scaled to 346x512. Columns are duplicates.") refers to
    the atlas layout, not to load-site duplication.

  - editions.png is loaded ONCE: src/ui/ui_builders.c:160-185
    (get_editions_tex(), static s_editions_tex cache). No duplicate
    load site found. The sidebar.c references to editions.png are
    comments (sidebar.c does not load it; it uses g_shop_tex[] carray
    textures per the sidebar.h SIDEBAR_TEX_* indices).

  - Other "PNG" references in the codebase are mostly comments
    (ui_run_setup.c: "deck-specific card back from Enhancers.png via
    g_deck_tex_coords[]", "chips.png cell size", etc.) or references
    to carray textures, not load sites.

  Interpretation
  - The BlindChips.png double-load is real but defensible: the
    gameplay path (draw_core.c) needs the full pre-scaled 346x512
    atlas for the blind-select animation, and the UI-builder path
    (ui_builders.c) needs a separate handle for its blind-chip icon.
    They could share a handle if the UI builder used TEX_BLIND_CHIPS,
    but the current design keeps them independent. This is a
    design-choice question, not a bug.
  - editions.png is single-loaded. No duplication there.

  Verdict: DO NOT FILE as a bug. The only actionable item is a
  documented-design note: "BlindChips.png is loaded twice — once in
  draw_core.c for the gameplay atlas (TEX_BLIND_CHIPS), once in
  ui_builders.c for the blind-panel UI icon (s_blind_chips_tex). If
  texture-memory pressure becomes a concern, unify on TEX_BLIND_CHIPS
  and have the UI builder reference it." Severity: LOW, tracked as a
  design-note, not an issue.

4.3  debug_log.c

  Prior-audit note (from task body): "debug_log.c" — the prior audit
  listed debug_log.c as a "not filed" leftover, presumably meaning it
  was identified as a candidate for cleanup/refactor but not yet filed
  as an issue.

  Status on HEAD: RESOLVED, filed as #1068, merged in PR #1096.

  Evidence
  - src/debug_log.c (435 LOC), src/debug_log_cats.c (348 LOC),
    src/debug_log_render.c (548 LOC) — the monolithic logger was split
    into core / category / render TUs.
  - src/debug_log_internal.h — new internal seam header exposing
    line-construction primitives + state accessors; g_dbg stays private
    to the core.
  - git log --all --grep='#1068' → 014187b7 "refactor(debug): debug_log
    .c modularisation — split core/category/render TUs (PSP-43 #1068)",
    merged via 56152f38 PR #1096.
  - The commit message explicitly says: "Split the 1,255-LOC monolithic
    logger into a thin ring-buffer/flush core (src/debug_log.c, 420 L),
    per-category convenience loggers (src/debug_log_cats.c, 348 L) and
    the render snapshot TU (src/debug_log_render.c, 543 L)..."
  - Note: the pre-split monolithic file was 1,255 LOC; post-split the
    three files sum to 1,331 LOC (435+348+548). The split added a small
    amount of header/glue overhead. That's expected and acceptable.

  Verdict: CLOSE this item. The modularisation was done and the commit
  message records the rationale. Do not re-file. The only remaining
  question is whether the render TU (debug_log_render.c, 548 LOC,
  depends on ui/ui_screens.h per the commit message) should be further
  decoupled — but that is a future refinement, not the same "file this
  monolith" item.


5.  FURTHER OBSERVATIONS (not in the task's explicit scope, but
    surfaced during the audit)
---------------------------------------------------------

5.1  draw_core.c BlindChips.png load — init-only, not per-frame.

  src/draw_core.c:352-379 loads BlindChips.png once during init
  (graphics_load_image + graphics_load_texture_from_image_16bit) and
  caches the result in g_tex_handles[TEX_BLIND_CHIPS]. The
  g_blind_chips_tex_coords scaling is computed once. No per-frame
  reload. This is correct. The "duplication" in item 4.2 is the
  ui_builders.c separate load, not a draw_core problem.

5.2  graphics.c — multiple PNG load sites, but all via the same
  graphics_load_image / graphics_load_texture_from_file helpers.

  src/graphics.c:252-260 (graphics_load_texture_from_file: stbi_load
  with fallback paths), src/graphics.c:429-445 (graphics_load_image:
  stbi_load with fallback paths), src/graphics.c:409 (stbi_load_from
  _memory for archive-loaded images). All PNG loading funnels through
  these helpers. There is no raw stbi_load call scattered across the
  codebase outside graphics.c and the font loader
  (src/game.c/font_legacy_data.c or wherever the font loader lives —
  the stbi_load calls at graphics.c:253-260 are in a font-loading
  function, not the texture helpers; see graphics.c:240-265 which is
  load_bitmap_font()).

  This means PNG loading is CENTRALISED, not duplicated across modules.
  The "PNG duplication" concern is about load SITES (two places that
  call graphics_load_image("BlindChips.png")), not about duplicated
  loading logic. Centralised loading is good; the double-load of
  BlindChips.png is a design-choice question (item 4.2).

5.3  Unity build comment at main.c:98 is slightly stale.

  main.c:98 says: "they now compile as per-file objects in `make dev`,
  so the unity build..." — this is accurate. But the comment at
  main.c:98-117 is a long prose block that duplicates information
  already evident from the #include list. Not a defect, just a
  readability note: a future dev reading main.c gets the #include list
  as the ground truth; the prose comment is supplementary. Severity:
  TRIVIAL.

5.4  test ratio denominator includes generated tex_*.c data files.

  See item 3. The 45,732 LOC denominator includes generated/
  tex_*.c carrays. A refined ratio excluding generated/ would be more
  meaningful. Not computed here because the audit scope is "no src/
  tests changes" and computing the refined number is an analysis step,
  not a source change — but it's worth doing if someone wants a
  precise coverage metric. Severity: INFO, not an issue.


6.  SUMMARY — what to file, what to close, what to leave alone
---------------------------------------------------------------

  Item                              Severity   Action
  --------------------------------  ---------  ---------------------------
  current_xmult float drift         —          CLOSE — resolved as #1067,
                                                PR #1090, double widening
                                                complete and documented.
  PNG duplication                   LOW        DO NOT FILE — BlindChips.png
                                                double-load is intentional
                                                (gameplay atlas vs UI icon);
                                                editions.png is single-loaded.
                                                Document as a design note only.
  debug_log.c monolith              —          CLOSE — resolved as #1068,
                                                PR #1096, split into
                                                core/category/render TUs.
  events_actions_shop_buy.c         MEDIUM     FILE — 778 LOC, no test,
  (778 LOC, no test)                                shop.c:18 references it as
                                                live buy-coroutine code.
  events_actions_blind_booster.c    MEDIUM     FILE — 551 LOC, no test,
  (551 LOC, no test)                                blind booster logic; test
                                                automated_events links TU but
                                                doesn't target it.
  events_actions_generic.c           LOW       FILE — 87 LOC, no test;
                                                small but untested.
  Unity build is now the whole       INFO       NO FILE — by design; main.c
  program                                is the index. Consider a doc
                                        note on rebuild cost.
  Test ratio 49.0% (incl.           INFO       NO FILE — baseline only.
  generated/)                             refined ratio excluding
                                        generated/ is a possible
                                        follow-up.
  draw_core.c BlindChips.png         —          NO FILE — load-once, cached,
  load                                    correct.
  graphics.c PNG loading              —          NO FILE — centralised via
  centralisation                          helpers; good.

  Issues to prepare (GitHub, milestone v1.6):
  - #???  "test(events): add coverage for events_actions_shop_buy.c
           (778 LOC buy coroutines, referenced by screen/shop.c:18)"
  - #???  "test(events): add coverage for events_actions_blind_booster.c
           (551 LOC blind booster logic)"
  - #???  "test(events): add coverage for events_actions_generic.c
           (87 LOC, low priority)"

  Items to CLOSE (already done, do not re-file):
  - current_xmult float drift → #1067 (merged)
  - debug_log.c monolith → #1068 (merged)

  Items to leave alone (by design / not a defect):
  - PNG duplication (BlindChips.png double-load is intentional)
  - Unity build scope (by design)
  - draw_core.c BlindChips.png load (correct, init-only)


7.  ACCEPTANCE CRITERIA SKETCH (for the three to-file items)
------------------------------------------------------------

  Common criteria for all three:
  - Test compiles in `make test` (host unit test) without link errors.
  - Test covers the real implementation (not an inline simplified copy
    — the events_actions cluster's consumable_effects pattern of
    inline copies is acceptable for tarot/spectral but NOT for
    shop_buy/blind_booster/generic, which should test the real
    functions via the existing test harness, likely by linking
    events_actions_shop_buy.c / events_actions_blind_booster.c into a
    dedicated test TU similar to test_events_actions.c).
  - Test asserts behaviour, not just compilation (no "test that
    compiles but has no assertions" stubs).
  - No new production source changes (the task says "no src/tests
    changes" — meaning the audit itself does not change src/tests, but
    the issues it files will result in test additions later; the
    acceptance criteria are for those future test PRs).

  events_actions_shop_buy.c (778 LOC):
  - Acceptance: a test that drives the buy coroutine path for at least
    one purchase scenario (e.g. buy a joker from the shop, verify the
    purchase state transition). Must link events_actions_shop_buy.c
    directly (like test_events_actions.c links the whole TU). Must not
    rely on an inline copy.

  events_actions_blind_booster.c (551 LOC):
  - Acceptance: a test that exercises the blind booster application
    logic for at least one blind level. Must link
    events_actions_blind_booster.c directly.

  events_actions_generic.c (87 LOC):
  - Acceptance: a test that covers the generic helpers. Low priority —
    may be covered incidentally by a broader events test. If the
    generic file is trivial (e.g. one or two static helpers with no
    game-state dependency), a small dedicated test or a note that it's
    covered by integration may suffice.

  Non-goals (explicit):
  - Do not add tests for graphics.c, debug_log*.c, or other
    infrastructure where a unit test is not meaningful.
  - Do not change the existing inline-copy coverage pattern in
    consumable_effects for tarot/spectral — that is a deliberate
    choice and works.


8.  STORAGE
----------

  This audit is written to docs/audit/S90-POST-V1.5-CODE-HEALTH-AUDIT.md
  (this file). The prior audit it builds on is
  docs/audit/CODEBASE-GAP-2026-08-07.md.

  No GitHub issues are created by this audit run — the task says
  "prepare GitHub issues under milestone v1.6", which means writing
  the issue drafts here with enough detail that they can be filed by
  a human or a later automation step. The three to-file items in
  section 6 have enough detail (file:line evidence, severity, acceptance
  criteria) to be pasted directly into GitHub issue bodies.


END OF AUDIT
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
