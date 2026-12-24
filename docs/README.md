---
type: index
status: done
area: project
tags: [index, docs, documentation]
---

# Docs

**Current** — the entry point to this repository's documentation. Verified 2026-09-19 against `github/main`.

Read [`STATUS.md`](STATUS.md) first for state rather than detail. Everything else here is one of
three things: guidance the repo stands behind, reference you look facts up in, or the dated record
of what was found. This page points at the document that owns a subject; it never restates it.

## How to read a document here

Every document under `docs/` leads a line with a bold status marker:

- `**Current**` — guidance the repo stands behind today.
- `**Reference**` — look-up material: mappings, inventories, research.
- `**Historical**` — a dated record. It reads as what was true when it was written, not as
  guidance now. Kept, not deleted: the thread from a later artefact back to its cause runs
  through it.
- `**Proposed**` — written, never ratified. Nothing should be built on it without a decision.
- `**Superseded**` — replaced by a named document, which the marker links.

A marker states what class a document belongs to. It is **not** a claim that its contents were
re-verified: where a document cites its own verification date, it says so itself.

## Start here

| Document | What it is |
|---|---|
| [`AGENTS.md`](../AGENTS.md) | Agent instructions: roles, delegation, tooling, and the claim/lease and mainline rules |
| [`STATUS.md`](STATUS.md) | Where the port stands, what is left, and why — the one state page |
| [`ARCHITECTURE.md`](ARCHITECTURE.md) | Build system, the 9 layers, the main loop, state machine, memory layout |
| [`project/CONTEXT.md`](project/CONTEXT.md) | Identity, platform constraints, conventions, key files |
| [`project/WORKFLOWS.md`](project/WORKFLOWS.md) | Build, test, deploy and asset commands |
| [`qa/README.md`](qa/README.md) | How to functionally test: scripted input, stage markers, headless, save states |
| [`agents/issue-tracker.md`](agents/issue-tracker.md) | GitHub issue tracker config (repo, conventions, external-PR rule, gh/gh api operations) for the Matt Pocock workflow |
| [`agents/triage-labels.md`](agents/triage-labels.md) | The skills' five triage roles, mapped onto this tracker's label strings |
| [`agents/domain.md`](agents/domain.md) | How the engineering skills read `GLOSSARY.md` and `docs/adr/` (single-context) |

## Current

### State

| Document | What it is |
|---|---|
| [`feature-parity.md`](feature-parity.md) | What the port has against the reference, plus the register of deliberate deviations |
| [`card-effect-audit-matrix.md`](card-effect-audit-matrix.md) | Per-card mechanics parity audit matrix: reference citation, expected mechanism, verdict and evidence (#2925) |

### Architecture and the game loop

| Document | What it is |
|---|---|
| [`card_rendering.md`](card_rendering.md) | Card rendering pipeline, end to end |
| [`background_animation.md`](background_animation.md) | The calm-plasma animated background |
| [`background-definition-trials.md`](background-definition-trials.md) | The border/definition trial matrix and decisions behind #2685 |
| [`background-felt-plasma-trials.md`](background-felt-plasma-trials.md) | What the felt/plasma trials learned: the felt is not a vortex |
| [`render-ownership.md`](render-ownership.md) | Who draws each band of a frame and who loads each texture handle — one owner per band, one owner per texture (#2311) |
| [`menu-subpage-guide.md`](menu-subpage-guide.md) | How to build a menu subpage |
| [`crash-debugging.md`](crash-debugging.md) | Crash to source: how to attribute a PSP crash |
| [`REVIEW_CHECKLIST.md`](REVIEW_CHECKLIST.md) | What to check before calling a game change done |

### Architecture decisions

| Document | What it is |
|---|---|
| [`adr/ADR-0001-ui-add-child-bool-seam.md`](adr/ADR-0001-ui-add-child-bool-seam.md) | **Current** — `ui_add_child` reports allocation failure instead of dropping silently |
| [`adr/ADR-0002-screen-root-slot-seam.md`](adr/ADR-0002-screen-root-slot-seam.md) | **Current** — screen roots migrate to the router slot seam one screen at a time |
| [`adr/ADR-0003-toolchain-env-not-code-verdict.md`](adr/ADR-0003-toolchain-env-not-code-verdict.md) | **Current** — toolchain absence is environment signal, never a code verdict |
| [`adr/ADR-0004-router-scoped-node-lookup.md`](adr/ADR-0004-router-scoped-node-lookup.md) | **Current** — node lookup scoped per screen, owned by the router |
| [`adr/ADR-0005-verification-tiers.md`](adr/ADR-0005-verification-tiers.md) | **Current** — verification is three tiers; the full suite belongs to the release |

### Motion

| Document | What it is |
|---|---|
| [`animation-requirements.md`](animation-requirements.md) | The motion spec, §1-§5.8, each line cited against the reference Lua |
| [`design/animation-timing.md`](design/animation-timing.md) | Animation timing spec — durations and easings the port uses |
| [`design/animation-reconciliation-2026-10-13.md`](design/animation-reconciliation-2026-10-13.md) | Clock reconciliation — port rows vs reference rows vs unpacked Lua (#2255; findings #2272–#2276) |
| [`design/animation-coverage-2026-09-15.md`](design/animation-coverage-2026-09-15.md) | Motion coverage map — every animation requirement probed against src/ |
| [`design/glossary.md`](design/glossary.md) | One-place definition of the terms used across the project's docs and code |

### UI system

| Document | What it is |
|---|---|
| [`design/component-library.md`](design/component-library.md) | Every reusable UI element, the vocabulary the screen specs are written in |
| [`design/edge-states.md`](design/edge-states.md) | Empty and edge state handling for every screen |
| [`design/font-hierarchy.md`](design/font-hierarchy.md) | Type scale and which font each label uses |
| [`design/input-matrix.md`](design/input-matrix.md) | Button mapping per screen |
| [`design/GUIDB-LINKS.md`](design/GUIDB-LINKS.md) | GUIDB reference screenshots linked to specs |
| [`design/PALETTE-TRACEABILITY.md`](design/PALETTE-TRACEABILITY.md) | GUIDB colours to spec hexes to runtime constants |
| [`design/AUDIT-SPEC-SYNC.md`](design/AUDIT-SPEC-SYNC.md) | Workflow for syncing audit findings to specs |
| [`architecture/diagrams/README.md`](architecture/diagrams/README.md) | Card system: lifecycle, hand input map, and the two positioning systems — generated, citations resolved by symbol lookup |
| [`architecture/screen-lifecycle.md`](architecture/screen-lifecycle.md) | How a screen's node tree is built, who owns its lifetime, and how `stage` / `sub_stage` / overlay became one mechanism (#1334) |
| [`design/visual-style-guide.md`](design/visual-style-guide.md) | Colours, typography, spacing — how the game is meant to look |

### Assets and textures

| Document | What it is |
|---|---|
| [`ASSETS.md`](ASSETS.md) | The canonical asset pipeline: source art to shipped texture name |
| [`texture-mapping.md`](texture-mapping.md) | Exhaustive source-texture to PSP texture mapping |
| [`texture-visual-check.md`](texture-visual-check.md) | The checklist for visually verifying a texture change |
| [`classifier.md`](classifier.md) | Crash triage and error-classification CLI: `scripts/classifier.py`, Laya/JEV backends |

### Project and workflow

| Document | What it is |
|---|---|
| [`project/GIT_WORKFLOW.md`](project/GIT_WORKFLOW.md) | Branch, PR and merge flow |
| [`project/RELEASING.md`](project/RELEASING.md) | The two numbers a build carries — build number from history, release version from the tag — the bump rule, and cutting a release |
| [`project/flip-runbook.md`](project/flip-runbook.md) | The ordered procedure that publishes PSPalatro — one check and one rollback per step, and the step that has neither |
| [`project/CHANGE_RECORDS.md`](project/CHANGE_RECORDS.md) | The change-record lifecycle — what needs a record and when |
| [`project/REFERENCES.md`](project/REFERENCES.md) | Index of the reference documents and type definitions |
| [`project/collaboration.md`](project/collaboration.md) | Team collaboration between OpenCode and Hermes |
| [`project/guide.md`](project/guide.md) | User guides and tutorials for new developers |
| [`project/quality.md`](project/quality.md) | The checks that keep the corpus honest, and the conventions they encode |

### Testing and hardware

| Document | What it is |
|---|---|
| [`qa/hardware-bench.md`](qa/hardware-bench.md) | The real-hardware bench pass (#1063) |
| [`qa/visual-capture-protocol.md`](qa/visual-capture-protocol.md) | The macOS capture-and-review protocol for visual changes |
| [`testing/ppsspp.md`](testing/ppsspp.md) | PPSSPP emulator usage, debugger commands, troubleshooting |
| [`testing/automation.md`](testing/automation.md) | PPSSPP MCP integration for automated testing |
| [`testing/scripts.md`](testing/scripts.md) | The scripts that drive an automated run: PPSSPP capture, the debugger client, golden sweeps |
| [`testing/unity-build-fidelity.md`](testing/unity-build-fidelity.md) | Unity-build fidelity expectations for host unit tests (#2325) |
| [`research/goldens-decision.md`](research/goldens-decision.md) | **Current** — the adopted public-tree option for #2617: keep the harness and map, drop the frames; the evidence for it and the public CI gap it leaves |
| [`jev-integration.md`](jev-integration.md) | JEV classification toolkit: crash/error/test triage, image and OCR classifiers, setup, patterns, costs |

### Performance

| Document | What it is |
|---|---|
| [`performance/profiling.md`](performance/profiling.md) | Performance profiling, frame timing, memory usage |

### Screen and system specs

One document per screen and one per game system. `_template.md` is where a new one starts.

| Document | What it is |
|---|---|
| [`design/specs/_template.md`](design/specs/_template.md) | The template a new screen spec starts from |
| [`design/specs/blind-select-corrections.md`](design/specs/blind-select-corrections.md) | Corrections to blind-select.md, read from the reference image |
| [`design/specs/blind-select.md`](design/specs/blind-select.md) | Screen: Blind Selection |
| [`design/specs/booster-open.md`](design/specs/booster-open.md) | Screen: Booster Pack Opening |
| [`design/specs/booster-packs.md`](design/specs/booster-packs.md) | Booster Packs — Specification |
| [`design/specs/boss-blinds.md`](design/specs/boss-blinds.md) | Boss Blinds — Specification |
| [`design/specs/boss-hand-rule-parity.md`](design/specs/boss-hand-rule-parity.md) | game_util_can_play_hand() checked against the reference's rule |
| [`design/specs/card-modifiers.md`](design/specs/card-modifiers.md) | Card Modifiers — Specification |
| [`design/specs/cashout.md`](design/specs/cashout.md) | Screen: Cash Out |
| [`design/specs/challenges.md`](design/specs/challenges.md) | Challenges — Specification |
| [`design/specs/collection-menu.md`](design/specs/collection-menu.md) | Screen: Collection Menu |
| [`design/specs/collection.md`](design/specs/collection.md) | Collection and achievements — the system, not the screen |
| [`design/specs/consumables.md`](design/specs/consumables.md) | Consumables — Specification |
| [`design/specs/credits.md`](design/specs/credits.md) | Screen: Credits |
| [`design/specs/decks.md`](design/specs/decks.md) | Decks — Specification |
| [`design/specs/game-mechanics.md`](design/specs/game-mechanics.md) | Game Mechanics — Specification |
| [`design/specs/game-over.md`](design/specs/game-over.md) | Screen: Game Over |
| [`design/specs/high-scores.md`](design/specs/high-scores.md) | Screen: High Scores |
| [`design/specs/ingame.md`](design/specs/ingame.md) | Screen: In-Game Playfield |
| [`design/specs/joker-grid.md`](design/specs/joker-grid.md) | Screen: Collection — Joker Grid View |
| [`design/specs/jokers.md`](design/specs/jokers.md) | Jokers — Specification |
| [`design/specs/main-menu.md`](design/specs/main-menu.md) | Screen: Main Menu |
| [`design/specs/negative-effects.md`](design/specs/negative-effects.md) | Negative Effects — Specification |
| [`design/specs/options-popup.md`](design/specs/options-popup.md) | Screen: Options Popup |
| [`design/specs/pause-overlay.md`](design/specs/pause-overlay.md) | Screen: Pause Overlay |
| [`design/specs/panel.md`](design/specs/panel.md) | Panel system — the build contract: draw order, locks, focus graph, transitions, acceptance |
| [`design/specs/poker-hands.md`](design/specs/poker-hands.md) | Poker Hands — Specification |
| [`design/specs/profile.md`](design/specs/profile.md) | Screen: Profile Select |
| [`design/specs/run-config.md`](design/specs/run-config.md) | Screen: Run Configuration |
| [`design/specs/run-info.md`](design/specs/run-info.md) | Screen: Run Info |
| [`design/specs/scoring.md`](design/specs/scoring.md) | Scoring / Activation Sequence — Specification |
| [`design/specs/settings-modal.md`](design/specs/settings-modal.md) | Screen: Settings Modal |
| [`design/specs/shop-pricing.md`](design/specs/shop-pricing.md) | Shop Pricing — Specification |
| [`design/specs/shop.md`](design/specs/shop.md) | Screen: Shop |
| [`design/specs/sidebar.md`](design/specs/sidebar.md) | Sidebar — Run Status Panel (all game phases) |
| [`design/wireframes/README.md`](design/wireframes/README.md) | Wireframes — sidebar, phases, panel and shop, for design approval |
| [`design/specs/stakes.md`](design/specs/stakes.md) | Stakes — Specification |
| [`design/specs/stats-modal.md`](design/specs/stats-modal.md) | Screen: Stats Modal |
| [`design/specs/tags.md`](design/specs/tags.md) | Tags — Specification |
| [`design/specs/vouchers.md`](design/specs/vouchers.md) | Vouchers — Specification |

## Reference

| Document | What it is |
|---|---|
| [`UI_RESEARCH.md`](UI_RESEARCH.md) | Indie-UI patterns and library assessment behind the PSP UI choices |
| [`font_test_research.md`](font_test_research.md) | Font and size research for the sidebar labels |
| [`research/small-text-rendering.md`](research/small-text-rendering.md) | **Current** — small-text rendering research for #2951: m6x11plus native grid, cutoff vs AA, LÖVE/Balatro pipeline, recommendation |
| [`porting/lua-to-c-psp.md`](porting/lua-to-c-psp.md) | LOVE/Lua to C porting decisions and the API mapping |
| [`project/RUNTIME_PNG_RELOAD.md`](project/RUNTIME_PNG_RELOAD.md) | Runtime PNG hot-reload cheat-sheet |
| [`qa/bench-log-template.md`](qa/bench-log-template.md) | The template a hardware bench log entry starts from |
| [`skill_gaps.md`](skill_gaps.md) | PSP gotchas — swizzle limit, colour format, build pitfalls |
| [`pspsdk/README.md`](pspsdk/README.md) | PSP SDK API reference, memory model, build system |
| [`pspsdk/memory.md`](pspsdk/memory.md) | PSP memory layout, VRAM, user memory, debugging |
| [`pspsdk/building.md`](pspsdk/building.md) | Makefile structure, compiler flags, build targets |
| [`templates/codegen.md`](templates/codegen.md) | Code generation templates for screens, jokers, consumables |
| [`architecture/README.md`](architecture/README.md) | The index of the architecture directory |
| [`architecture/c-api-reference.md`](architecture/c-api-reference.md) | The C API this repo exposes, by header |
| [`architecture/data-structures.md`](architecture/data-structures.md) | The structs, enums and typedefs the port is built on |
| [`architecture/game-systems.md`](architecture/game-systems.md) | One row per game system, with the module that owns it |
| [`architecture/SIDEBAR-MIGRATION-PLAN.md`](architecture/SIDEBAR-MIGRATION-PLAN.md) | **Current** — plan for moving the sidebar from hand-written positions to container-based layout (#1494) |
| [`design/README.md`](design/README.md) | The index of the design directory |
| [`plans/README.md`](plans/README.md) | The index of the plans directory |
| [`porting/README.md`](porting/README.md) | The index of the porting directory |
| [`roadmaps/README.md`](roadmaps/README.md) | The index of the roadmaps directory |
| [`project/doc-generation.md`](project/doc-generation.md) | What is generated in the docs, and what is written by hand |

## Proposed

| Document | What it is |
|---|---|
| [`UI_DESIGN.md`](UI_DESIGN.md) | UI review with recommendations; its own status line reads 'pending approval' |
| [`architecture/overview.md`](architecture/overview.md) | A written-up tour of the layers, never ratified — `docs/ARCHITECTURE.md` is the page that stands |
| [`performance/tracking.md`](performance/tracking.md) | An automated performance tracker — never built; the recorded measurements are the archive |
| [`project/backup.md`](project/backup.md) | A backup strategy — never built; git history on the remote is the backup |
| [`public/issue-tracker.md`](public/issue-tracker.md) | **Proposed** — the tracker document the public repository would carry: no leases, the claim as a comment (#2614) |
| [`public/tracker-migration.md`](public/tracker-migration.md) | **Proposed** — the maintainer's checklist for moving open issues to the public tracker, and for the claim command that cannot work there (#2614) |

## Obsidian Vault

| Document | What it is |
|---|---|
| [`obsidian-plugin-audit.md`](obsidian-plugin-audit.md) | Full audit of viable Obsidian plugins for the vault |

## Historical

Dated records. Do not read these as guidance — the marker on each says what it recorded and
when.

| Document | What it is |
|---|---|
| [`ORIENTATION-v1.6.md`](archive/ORIENTATION-v1.6.md) | The v1.6 research baseline memo — what the v1.6 questions were |
| [`OVERLAY_AUDIT.md`](archive/OVERLAY_AUDIT.md) | Overlay backdrop, layer assignment and entry-animation audit |
| [`architecture/daemon-dispatch-retry-design.md`](architecture/daemon-dispatch-retry-design.md) | Design for the Multica daemon repo, not for this one — parked here from a shared session |
| [`architecture/development-strategy.md`](architecture/development-strategy.md) | Session lessons; its asset-pipeline section is superseded by docs/ASSETS.md |
| [`architecture/sidebar-architecture-review.md`](architecture/sidebar-architecture-review.md) | Sidebar architecture review, before the single-path refactor |
| [`code-health.md`](archive/code-health.md) | Code health audit — standardisation, refactoring, modularisation |
| [`design/menu-revamp-spec.md`](design/menu-revamp-spec.md) | Menu revamp implementation status; the revamp landed |
| [`mcp-ppsspp-spike.md`](archive/mcp-ppsspp-spike.md) | The mcp-ppsspp viability spike — what the debugger can and cannot do |
| [`parity-audit-825.md`](archive/parity-audit-825.md) | Parity audit #825 — boss blinds, enhancements, seals, ante tables |
| [`performance_baseline.md`](archive/performance_baseline.md) | The July 2026 performance baseline |
| [`performance_gameplay_2026-09.md`](archive/performance_gameplay_2026-09.md) | What this repo can and cannot measure about frame cost |
| [`performance_profile_2026-08.md`](archive/performance_profile_2026-08.md) | psp-gprof pass, August 2026 (issue #954) |
| [`plans/sidebar-single-path-refactor.md`](plans/sidebar-single-path-refactor.md) | The plan that preceded #1332 and #1494; the tracker owns the remaining work |
| [`plans/phase-1-ai-workflow-adoption.md`](plans/phase-1-ai-workflow-adoption.md) | Adopt the four Tier-1 AI practices: pre-push gate, CI concurrency, plan convention (2026-10-11) |
| [`plans/2253-unmerged-branches-artefact-test.md`](plans/2253-unmerged-branches-artefact-test.md) | Teach check-unmerged-branches the artefact test (#2253) |
| [`plans/2254-status-freshness-bound.md`](plans/2254-status-freshness-bound.md) | Bound STATUS.md stamp freshness at 120 commits (#2254) |
| [`plans/2550-2553-owned-row-deck-blind-select.md`](plans/2550-2553-owned-row-deck-blind-select.md) | The owned row, the deck column and blind select's three panels inside the panel (#2550, #2553) |
| [`plans/2554-locks-and-drop.md`](plans/2554-locks-and-drop.md) | Two locks with different lifetimes, the queued press, and the 18-frame drop into the dock (#2554) |
| [`plans/2638-two-guards.md`](plans/2638-two-guards.md) | Two read-only guards: the primary checkout off `main`, and `.gitignore` rules dead for tracked files (#2638) |
| [`plans/2551-shop-overlay.md`](plans/2551-shop-overlay.md) | The shop overlay in the panel's rect: rows 1:3 and 2:2, the any-type shelf, the 20-frame entry (#2551) |
| [`plans/2552-cashout-overlay.md`](plans/2552-cashout-overlay.md) | Cash-out overlay 59 in the panel's rect, fitted rows, Continue button and shared 20-frame entry (#2552) |
| [`plans/2562-reparent-ingame-content.md`](plans/2562-reparent-ingame-content.md) | Re-parent the in-game content into the table and dock (#2562) |
| [`plans/2586-golden-evidence.md`](plans/2586-golden-evidence.md) | A mismatch keeps the frame it compared: bbox in the verdict, frame retained, comparison extracted so it is testable (#2586) |
| [`plans/2566-record-scope.md`](plans/2566-record-scope.md) | A golden record derives its scope, and `--all` is explicit (#2566) |
| [`plans/2565-golden-source-map.md`](plans/2565-golden-source-map.md) | Complete the golden source map, and make the check say when it is not (#2565) |
| [`plans/2850-stats-tabs.md`](plans/2850-stats-tabs.md) | The stats screen's four tabs, in the settings strip's containers and type (#2850) |
| [`plans/2877-deck-preview.md`](plans/2877-deck-preview.md) | The deck preview page: 440×250 panel with four hand-overlap suit rows, header counts, footer detail and focus ring (#2877) |
| [`plans/2880-runinfo.md`](plans/2880-runinfo.md) | The run-info page: one focusable node, the scroll window and the banded rows (#2880) |
| [`plans/2886-booster-count.md`](plans/2886-booster-count.md) | The shelf's capacity and its live count are different numbers; the pack buy must only shrink the second (#2886) |
| [`plans/2876-shop-pack-survivor.md`](plans/2876-shop-pack-survivor.md) | Compaction cancels shelf animation events and re-centres the surviving pack; the remaining pack no longer draws with alpha 0 after opening the other (#2876) |
| [`plans/2926-card-audit-matrix-foundation.md`](plans/2926-card-audit-matrix-foundation.md) | Audit matrix foundation, shared host-test fixtures and the Crafty Joker pilot for the card-effect sweep (#2926) |
| [`plans/2927-table-joker-sweep.md`](plans/2927-table-joker-sweep.md) | Reference-driven audit of all 94 table-driven joker rows, fixes for confirmed mismatches and regression tests (#2927) |
| [`plans/2928-custom-joker-parity-sweep.md`](plans/2928-custom-joker-parity-sweep.md) | Reference-driven audit of all 56 custom-case joker handlers, fixes for confirmed mismatches and regression tests (#2928) |
| [`plans/2929-tarot-parity-sweep.md`](plans/2929-tarot-parity-sweep.md) | Reference-driven audit of all 22 tarot cards, gates, pools and pricing, fixes for confirmed mismatches and regression tests (#2929) |
| [`plans/2930-planet-parity-sweep.md`](plans/2930-planet-parity-sweep.md) | Reference-driven audit of all 12 planets, hand-level formula, pool/usage wiring and regression tests (#2930) |
| [`plans/2931-spectral-parity-sweep.md`](plans/2931-spectral-parity-sweep.md) | Reference-driven audit of all 18 spectral cards, hand/deck mechanics, seals/editions, Joker pools, Ectoplasm persistence and gates (#2931) |
| [`plans/2932-voucher-parity-sweep.md`](plans/2932-voucher-parity-sweep.md) | Reference-driven audit of all 32 vouchers, costs/rounding, shop pool and unlocks, pack/scoring wiring, Magic Trick/Illusion cards and Profile v8 (#2932) |
| [`plans/2933-boss-blind-parity-sweep.md`](plans/2933-boss-blind-parity-sweep.md) | Reference-driven audit of all 28 Boss Blinds and 5 custom deviations, selection/rewards, disable/lifecycle, score timing, Matador and SaveData v21 (#2933) |
| [`plans/2934-enhancement-edition-seal-sweep.md`](plans/2934-enhancement-edition-seal-sweep.md) | Reference-driven audit of all 8 enhancements, 5 editions (Base/Foil/Holographic/Polychrome/Negative) and 4 seals, scoring order, held/end-of-round/discard triggers and regressions (#2934) |
| [`plans/2935-deviation-register-reconciliation-sweep-closeout.md`](plans/2935-deviation-register-reconciliation-sweep-closeout.md) | Card-effect sweep closeout: audit-matrix completeness and evidence validation, deviation-register review, lost-round end_round fix and final verification (#2935) |
| [`plans/2957-retro-environment-guards.md`](plans/2957-retro-environment-guards.md) | Retro environment guards: Python preflight, green pre-commit baseline, worktree derived-assets provisioning and gh-safe-close wrapper (#2957) |
| [`plans/3038-status-check-and-public-sync.md`](plans/3038-status-check-and-public-sync.md) | Honour `PSP_LATRO_REF` in doc-status and add `make status-check` online queue verification (#3038) |
| [`plans/3041-golden-update-batch.md`](plans/3041-golden-update-batch.md) | Record and verify multi-screen `golden-update` refreshes through the one-boot batch lane (#3041) |
| [`plans/3043-status-check-review-fixes.md`](plans/3043-status-check-review-fixes.md) | Fix status-check online semantics from the #3038 review: stamped-sha block check, clean gh failures, docs/tests (#3043) |
| [`plans/2960-tags-not-working.md`](plans/2960-tags-not-working.md) | Tag system reconciled with the reference: assignment timing, trigger dispatch, effects, shop integration and SaveData v22 (#2960) |
| [`plans/2964-tag-ui.md`](plans/2964-tag-ui.md) | Tag UI follow-up: reference atlas cell mapping, one in-game display, descriptions and focusable tag tooltips (#2964) |
| [`plans/2961-diagnostic-save-isolation.md`](plans/2961-diagnostic-save-isolation.md) | Diagnostic/capture builds never persist synthetic saves; MEM_MEASURE's all-discovered collection can no longer unlock decks or overwrite `collection.dat` (#2961) |
| [`plans/2682-landing-gate-scope.md`](plans/2682-landing-gate-scope.md) | Landing gate defaults to four capture workers and only escalates benign `src/main.c` edits when they touch unity includes or draw/text code (#2682) |
| [`plans/2855-locked-deck-preview.md`](plans/2855-locked-deck-preview.md) | Locked decks preview the locked card back in run setup, on initial build and on deck change (#2855) |
| [`plans/2569-new-file-scope.md`](plans/2569-new-file-scope.md) | New source files inherit screens declaring same-stem module siblings; orphans still sweep all screens (#2569) |
| [`plans/2567-build-number-golden-scope.md`](plans/2567-build-number-golden-scope.md) | A changed build number claims the golden.json build-number screens (menu and title) in scope and staleness (#2567) |
| [`plans/2675-display-config.md`](plans/2675-display-config.md) | Make the GE display configuration a pure, host-testable value and assert graphics_init consumes it before drawing (#2675) |
| [`plans/2559-golden-update-args.md`](plans/2559-golden-update-args.md) | Reject repeated `--screens`, `--all` conflicts and wrong `name:id` pairs in golden-update (#2559) |
| [`plans/2857-discovery-predicate.md`](plans/2857-discovery-predicate.md) | Make `game_item_is_undiscovered` a thin delegate to `game_collection_item_known` and link the owner in affected host suites (#2857) |
| [`plans/2856-wireframe-self-contained.md`](plans/2856-wireframe-self-contained.md) | Define wireframe self-contained default and declare collections-d1 external data/sprite exception (#2856) |
| [`plans/2593-unmapped-allowlist.md`](plans/2593-unmapped-allowlist.md) | Reasoned allowlist for known-uncovered sources, printed by edit-gate; unmapped count visible and new gaps stay exit 3 (#2593) |
| [`plans/2592-retired-targets.md`](plans/2592-retired-targets.md) | Check live docs for retired pre-merge target names and update them to the current gate tiers (#2592) |
| [`plans/2595-agents-classifier.md`](plans/2595-agents-classifier.md) | Move optional JEV/Laya classifier API reference out of AGENTS.md into one docs pointer, cutting 80 always-loaded lines (#2595) |
| [`plans/2527-gamespeed-pause.md`](plans/2527-gamespeed-pause.md) | Pin pause-overlay Settings Game Speed forwarding and existing sequence-clock scaling tests (#2527) |
| [`plans/2588-edit-gate-base.md`](plans/2588-edit-gate-base.md) | Pin edit-gate base resolution: refuse missing/shadowed integration refs, report changed paths on a clean commit-bearing branch (#2588) |
| [`plans/2594-lease-claim-no-verify.md`](plans/2594-lease-claim-no-verify.md) | Lease claim/release ref pushes use `--no-verify` so a dirty code tree cannot mask a claim as a transport failure (#2594) |
| [`plans/2568-steering-scoped-golden.md`](plans/2568-steering-scoped-golden.md) | Versioning steering names menu:0/title:4 and the scoped golden-update command, pointing at the golden README map/scope (#2568) |
| [`plans/2680-memory-log-total-kb.md`](plans/2680-memory-log-total-kb.md) | Remove the hardcoded `total_kb` memory log field; keep only measured `free_kb` / `max_block_kb` and pin the absence (#2680) |
| [`plans/2602-shared-infra-closure.md`](plans/2602-shared-infra-closure.md) | Scope `shared_infra` golden widening by the fixture frame-source closure; global headers keep all 25, unreachable shared files claim none (#2602) |
| [`plans/2734-edit-gate-suite-rc.md`](plans/2734-edit-gate-suite-rc.md) | Pin the edit-gate per-suite rc reset with a regression test: one failed suite must not mark later suites failed (#2734) |
| [`plans/2585-golden-baseline-status.md`](plans/2585-golden-baseline-status.md) | Freeze the stale 25-screen pixel golden baseline as known-red, add `make golden-status` and `landing-gate --no-pixels` until a deliberate all-25 refresh (#2585) |
| [`plans/2658-disc-id-sfo-wiring.md`](plans/2658-disc-id-sfo-wiring.md) | Reject reordering `-s DISC_ID=`/`-s DISC_VERSION=` SFOFLAGS and guard the `DISC_ID=` override/rebuild inputs (#2658) |
| [`plans/2875-negative-edition-shop-row.md`](plans/2875-negative-edition-shop-row.md) | Joker/consumable editions (including Ectoplasm's Negative inversion) render through shared helpers in the shop and in-run direct-drawn rows (#2875) |
| [`plans/2854-seal-collection-cell.md`](plans/2854-seal-collection-cell.md) | Collection seals draw at 26px centred over a card face instead of stretching to the cell (#2854) |
| [`plans/2937-resume-card-positions.md`](plans/2937-resume-card-positions.md) | Restore owned joker/consumable draw positions and initialise their draw state on resume (#2937) |
| [`plans/2938-hand-card-selection.md`](plans/2938-hand-card-selection.md) | Hand card selection uses actual selected flags, repeat navigation and replayed releases (#2938) |
| [`plans/2941-collection-card-mapping.md`](plans/2941-collection-card-mapping.md) | Card atlas coordinates and discovery timing: collection unlocks match the reference (#2941) |
| [`plans/2976-collection-mapping.md`](plans/2976-collection-mapping.md) | Collection cell order, locked/undiscovered assets by set, 32 booster variants and edition Base cell (#2976) |
| [`plans/2943-sticker-visibility.md`](plans/2943-sticker-visibility.md) | Sticker modifiers no longer leak into challenge/non-sticker runs; ability stickers draw when present and the setting gates in-run win stickers (#2943) |
| [`plans/2859-title-golden-re-record.md`](plans/2859-title-golden-re-record.md) | Re-record the stale title golden against the deployed baked splash backdrop; document the runtime-asset requirement for recording (#2859) |
| [`roadmaps/v1.5.md`](roadmaps/v1.5.md) | The v1.5 plan, 34/34 closed — the record of what was planned, not a to-do list |
| [`roadmaps/v1.6.md`](roadmaps/v1.6.md) | The v1.6 plan, 16/17 closed — the open exception is #1063 |
| [`round_flow_audit.md`](archive/round_flow_audit.md) | Round and ante progression flow audit |
| [`issues/1688-lease-push-retry.md`](issues/1688-lease-push-retry.md) | Issue #1688 — retry the lease-claim push once when the transport leaves the ref unset |
| [`issues/1689-text-fit-followups.md`](issues/1689-text-fit-followups.md) | Issue #1689 — text-fit follow-ups from the blind-select pass |
| [`issues/2377-ui-core-state.md`](issues/2377-ui-core-state.md) | Issue #2377 — UI-core state survey: remaining globals, builder fan-in, build-in-draw sites |

## Superseded

| Document | What it is |
|---|---|
| [`texture_pipeline.md`](archive/texture_pipeline.md) | The pre-2026-08 pipeline design |
| [`visual-animation-audit.md`](archive/visual-animation-audit.md) | Superseded for motion; kept for its art and asset-pipeline findings |
| [`docs/assets/pipeline.md`](assets/pipeline.md) | Superseded by [`ASSETS.md`](ASSETS.md); the generic pipeline it described was never built |

## Dated record corpora

Three directories hold dated material that is exempt from the per-document status rule. Each has
an index that lists its contents, and each is append-only.

| Directory | What it holds | Its index |
|---|---|---|
| `changes/` | One record per change merged to `main` — the audit trail | [`changes/INDEX.md`](changes/INDEX.md) |
| `audit/` | Dated codebase, UI and pipeline audits | [`audit/README.md`](audit/README.md) |
| `pipeline/` | Review-sweep verdicts parked out of the repository root | [`pipeline/README.md`](pipeline/README.md) |

## Adding or moving a document

1. Give it a status marker within its first lines — the rule the checker enforces.
2. Add its row to the table for its class on this page. A document no index names is
   unreachable however good it is.
3. Run `python3 scripts/check-doc-index.py`. It asserts that every document under `docs/` is
   either named here or inside one of the three corpora, that each named document carries a
   status marker, that every relative link in `docs/` and the root `*.md` resolves, and that every
   backticked `docs/ src/ scripts/ tests/ tools/ assets/ specs/` path in a live document resolves —
   a path carrying a line suffix (`src/game.c:120`) resolves on both halves, so the file has to
   exist and the line has to be inside it, and a code location written without a directory prefix
   (`input_shop.c:232`) is read by basename and bounded the same way, against every file of that
   name; a basename this tree does not have at all (the LÖVE sources' `card.lua`) is not a repo
   path and is left alone. A path
   that is deliberately absent (generated, a build output, or a retired name a document records on
   purpose) is listed in the checker's `ABSENT` list *and* the line naming it must say so. It runs
   in the commit lane and as a step of `make release-gate`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
